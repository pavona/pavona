import os
from concurrent.futures import ThreadPoolExecutor, as_completed
from typing import Sequence, Tuple

import numpy as np
import tqdm
import vogls as vg
from scalib.metrics import Ttest

NS = 1_000
CYCLE = 10 * NS
RUN_TIME = 100 * CYCLE
NUM_RUNS = 75_000
SEED = 0x5CA1AB1E  # Base seed for the randomness fed into the DUT.
WORKERS = os.cpu_count() or 1  # Number of parallel workers.


class Aes:
    def __init__(self, seed: int = SEED) -> None:
        # fmt: off
        dgn = vg.DesignBuilder(
            [
                "./tb/aes_cipher_core_sca_tb.v",   # Test bench / Top Module
                "./build/aes_cipher_core_slang.v", # yosys+slang netlist
            ],
            # The S-Box is baked into the netlist by `make slang SBOX=<N>`:
            # 2 = CanrightMasked, 3 = CanrightMaskedNoreuse, 4 = DOM.
        ).elaborate(top_level_module="aes_cipher_core_sca_tb")

        s = dgn.signals
        self.PlainTextShare0 = s.resolve("PlainTextShare0", options="w") # [127:0]
        self.PlainTextShare1 = s.resolve("PlainTextShare1", options="w") # [127:0]
        self.KeyShare0    = s.resolve("KeyShare0", options="w")          # [255:0]
        self.KeyShare1    = s.resolve("KeyShare1", options="w")          # [255:0]
        self.CipherText   = s.resolve("CipherText", options="r")         # [127:0]
        self.entropy_seed = s.resolve("entropy_seed", options="w")       # [191:0]
        self.prd_clearing = s.resolve("prd_clearing", options="w")       # [127:0]

        # Do not trace testbench signals.
        self.hd = dgn.trace_hamming_distance(
            query="aes_cipher_core_sca_tb.u_aes_cipher_core",
        )

        dgn = dgn.lower()
        state, dgn = dgn.to_cranelift()

        self.dgn = dgn
        self.initial_state = state
        self.rng = np.random.default_rng(seed)

    def draw_mask_seeds(self) -> Tuple[int, int, int, int]:
        return tuple(int(self.rng.integers(1 << 62)) for _ in range(4))

    def trace(
        self,
        pt: vg.Bits,
        key: vg.Bits,
        mask_seeds: Tuple[int, int, int, int],
    ) -> Tuple[vg.Bits, np.ndarray]:
        assert pt.size == 128
        assert key.size == 256
        s_data, s_key, s_entropy, s_prd = mask_seeds
        data_mask = vg.Bits.random_from_seed(128, s_data)
        key_mask = vg.Bits.random_from_seed(256, s_key)
        entropy_seed = vg.Bits.random_from_seed(192, s_entropy)
        prd_clearing = vg.Bits.random_from_seed(128, s_prd)

        # Mask here, so the unmasked values never enter the design.
        state = self.initial_state.fork()
        self.dgn.signals.set(state, self.PlainTextShare0, int(pt) ^ int(data_mask))
        self.dgn.signals.set(state, self.PlainTextShare1, data_mask)
        self.dgn.signals.set(state, self.KeyShare0, int(key) ^ int(key_mask))
        self.dgn.signals.set(state, self.KeyShare1, key_mask)
        self.dgn.signals.set(state, self.entropy_seed, entropy_seed)
        self.dgn.signals.set(state, self.prd_clearing, prd_clearing)

        self.dgn.start_trace(state, self.hd)

        self.dgn.run_until(state, RUN_TIME, world=vg.World.quiet())

        ct = self.dgn.signals.get(state, self.CipherText)

        hd = self.dgn.extract_trace(state, self.hd)
        hd = np.asarray(hd.window_sum(width=CYCLE, start=0, end=RUN_TIME), dtype=np.float64)

        return (ct, hd)

    def collect(
        self,
        jobs: Sequence[Tuple[vg.Bits, vg.Bits, Tuple[int, int, int, int]]],
        *,
        desc: str = "",
        workers: int = WORKERS,
    ) -> np.ndarray:
        # Run `jobs` over the thread pool, returning the traces in job order.
        out: list[np.ndarray | None] = [None] * len(jobs)
        with ThreadPoolExecutor(max_workers=workers) as pool:
            futures = {
                pool.submit(self.trace, pt, key, seeds): i
                for i, (pt, key, seeds) in enumerate(jobs)
            }
            for fut in tqdm.tqdm(
                as_completed(futures),
                total=len(jobs),
                desc=desc,
            ):
                i = futures[fut]
                _ct, hd = fut.result()
                out[i] = hd
        return np.array(out)


aes = Aes()

# Sanity check.
FIXED_PT = vg.Bits.from_hex(128, "ffeeddccbbaa99887766554433221100")
FIXED_KEY = vg.Bits.from_hex(256, "0f0e0d0c0b0a09080706050403020100")
ct = vg.Bits.from_hex(128, "5ac5b47080b7cdd830047b6ad8e0c469")
gotten, _hd = aes.trace(FIXED_PT, FIXED_KEY, aes.draw_mask_seeds())
assert gotten == ct

# Fixed-vs-random TVLA.
pt_rng = np.random.default_rng(SEED ^ 0xFF1)
fixed_jobs = [(FIXED_PT, FIXED_KEY, aes.draw_mask_seeds()) for _ in range(NUM_RUNS)]
random_jobs = [
    (
        vg.Bits.random_from_seed(128, int(pt_rng.integers(1 << 62))),
        FIXED_KEY,
        aes.draw_mask_seeds(),
    )
    for _ in range(NUM_RUNS)
]

fixed = aes.collect(fixed_jobs, desc="fixed")
random = aes.collect(random_jobs, desc="random")


# Quantize (linearly) to 16-bit integers.
def to_int16(*sets):
    lo = np.min([s.min(0) for s in sets], axis=0)
    hi = np.max([s.max(0) for s in sets], axis=0)
    full = np.iinfo(np.int16).max - np.iinfo(np.int16).min
    scale = np.minimum(1.0, full / np.maximum(hi - lo, 1e-12))
    return [np.rint((s - lo) * scale + np.iinfo(np.int16).min).astype(np.int16) for s in sets]


fixed, random = to_int16(fixed, random)

traces = np.concatenate([random, fixed])
labels = np.repeat(np.array([0, 1], dtype=np.uint16), NUM_RUNS)

# 1st-order univariate T-Scores
ttest = Ttest(d=1)
ttest.fit_u(traces, labels)
ttest1 = np.nanmax(ttest.get_ttest()[0])

# 2nd-order univariate T-Scores
ttest = Ttest(d=2)
ttest.fit_u(traces, labels)
ttest2 = np.nanmax(ttest.get_ttest()[1])

print(f'{{ "ttest1": {ttest1}, "ttest2": {ttest2} }}')
