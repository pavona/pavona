<!-- BEGIN-FEATURE: CLKMGR.ENABLE.PERIPH_CLK -->
<!-- BEGIN-FEATURE: CLKMGR.HINT.TRANS_CLK -->
<%text># Theory of Operation</%text>

Clock management is divided into groups.
Each group has specific attributes and controls whether software is allowed to influence individual clocks during the active power state.
For low power states, please see [power manager](../../pwrmgr/README.md).

The grouping is derived from the chip partition and related security properties.
For illustrative purposes, this document uses the following assumed chip partition

![Example chip partition](example_chip_partition.svg)

The actual partition may differ per design, however the general principles are assumed to be the same.
Each group can be made up of more than 1 source clock.
The clocks themselves may be asynchronous - the grouping is thus a logical grouping instead of a physical one.

The grouping is summarized in the table below and described in more detail afterwards.
The table shows the group name, the modules that belong to each group, and whether SW can directly (via register control) or indirectly (via wait-for-interrupt) influence the state of the clock in the form of clock gating.

| Group           | Frequencies         | Modules                                                             | Software | Wait for Interrupt |
| --------------- | ------------------- | ------------------------------------------------------------------- | -------- | ------------------ |
| Power-up        | 100~200KHz, 24MHz   | `clkmgr`, `pwrmgr`, `rstmgr`, `pinmux`                              | No       | No                 |
| Transactional   | ~100MHz             | `acc`, `aes`, `kmac`, `hmac`, `keymgr` / `keymgr_dpe`               | Yes (1)  | No (2)             |
| Infrastructural | 24MHz, ~100MHz      | Fabric, Fabric gaskets (iopmp), Memories                            | No       | No (2)             |
| Security        | 24MHz, ~100MHz      | `alert_handler`, `entropy_src`, `lc_ctrl`, `rv_plic`, `sensor_ctrl` | No       | No                 |
| Peripheral      | 24MHz, 48MHz, 96MHz | `i2c`, `spi_host`, `spi_device`, `uart`, `usbdev`, others           | Yes      | No (2)             |
| Timers          | 100-200KHz, 24MHz   | `aon_timer`, `rv_timer`                                             | No       | No                 |

* 1 - Transactional clock group's software control is only a software hint.
* 2 - Wait-for-interrupt gating is not implemented in this design. These groups are the ones it
  would apply to if it were added, see [wait-for-interrupt gating](#wait-for-interrupt-wfi-gating).

<%text>## Power-up Clock Group</%text>

The group refers to modules responsible for power up, such as power, reset and clock managers.
Large portions of these modules operate to release clocks and resets for the rest of the design, thus cannot operate on gated versions of the clocks themselves.
They are the only group running clocks directly from the source.
All follow groups are derived after root clock gating.
See [block diagram](#block-diagram) for more details.
<!-- END-FEATURE: CLKMGR.ENABLE.PERIPH_CLK -->

<%text>## Transactional Clock Group</%text>

This group refers to the collection of modules that are transactional by nature (example: `hmac` / `aes` / `kmac`).
This means these modules perform specific tasks (for example encrypt, decrypt or hashing).
While performing these tasks, it is unsafe to manipulate or change the clocks.
Once these tasks are complete, the clocks can be safely shut-off.

To ensure such behavior on the clocks, The final clock enable is qualified with an `Idle` indication to signify that a transaction is ongoing and manipulation of the clock is not permitted.
The `Idle` signal must be sourced from the transactional modules and sent to the clock manager.

For this group software can only express its intent to shut-off, and does not have full control over the final state.
This intent is indicated with a register in the clock manager register file, see [`CLK_HINTS`](registers.md#clk_hints).

Even when the hint is set, the `Idle` does not directly manipulate the clock.
When an idle indication is received, the `clkmgr` counts for a period of 10 local clocks to ensure the idle was not a glitch.

Wait-for-interrupt based control is already a software hint, it can thus be applied to this group with the same `Idle` requirement.

For modules in this group, each module can be individually influenced, and thus each has its own dedicated clock gating logic.
The added benefit of allowing software control in this group is to save power, as some transactional modules can be both power and area hungry.
<!-- END-FEATURE: CLKMGR.HINT.TRANS_CLK -->

<%text>## Infrastructure Clock Group</%text>

This group refers to the collection of modules that support infrastructure functions.

If the clocks to these modules are turned off, there may not be a way to turn them back on and could thus result in system deadlock.
This includes but is not limited to:
* Turning off fabric / gasket clocks, and thus having no way to access the fabric and resume the clock.
* Turning off memory clocks such that there is no way to execute code that would resume the clocks.

For this group, there is no reason to allow software control over the clocks, as it could be used to create a system deadlock where after disabling infrastructure clocks there is no way to turn them back on.
Wait-for-interrupt controls however can be used, as long as there is a way to break the processor out of wait-for-interrupt and handle other bus hosts, while also separating the functional portions from bus access.
See Wait-for-interrupt clock gating for more details.

<%text>## Security Clock Group</%text>

The security clock group is made up of security modules that either have background functions (entropy, alert manager, sensors) or perform critical security functions where disabling clocks could have unexpected side effects (life cycle, otp, pinmux, plic).

For this group, no software influence over the clock state is allowed during the active state.
The clocks are always running as long as the source is on.

This group is not functionally identical to the power-up group.
The power-up group is run on clocks directly from the clock source, while the security group is derived after root clock gating.

<%text>## Timer Clock Group</%text>

The timer clock group is composed of modules that track time for various purposes.
As influencing time can change the perspective of software and potentially reveal security vulnerabilities, the clock state for these modules cannot be directly or indirectly influenced by software.

Functionally, this group is identical to the security group.

<!-- BEGIN-FEATURE: CLKMGR.ENABLE.PERIPH_CLK -->
<%text>## Peripheral Clock Group</%text>

The peripheral clock group is composed of I/O peripherals modules.
By their nature, I/O peripherals are both transactional and most of the time not security critical - so long as proper care is taken to sandbox peripherals from the system.

These modules can be both directly and indirectly controlled by software.
The controls can also be individual to each peripheral.
<!-- END-FEATURE: CLKMGR.ENABLE.PERIPH_CLK -->

<%text>## Wait-for-Interrupt (`wfi`) Gating</%text>

Wait-for-interrupt clock gating refers to the mechanism of using a processor's sleep indication to actively gate off module clocks.

**This design does not implement `wfi` gating.**
No clock in any group is affected by the processor's sleep indication, and there is no register or hardware interface through which it could be.
The rest of this section records how the mechanism would apply to each group should it ever be added, and why it was left out.
Of the groups enumerated, only transactional, infrastructural and peripheral groups could be influenced by `wfi`.

As `wfi` is effectively a processor clock request, there are subtleties related to its use.
The interaction with each clock group is briefly described below.

<%text>### Transactional Clock Group `wfi` Gating</%text>

While `wfi` gating can be applied to this group, the modules in this category are already expected to be turned off and on by software depending on usage.
Specifically, these modules are already completely managed by software when not in use, thus may not see significant benefit from `wfi` gating.

<%text>### Peripheral Clock Group `wfi` Gating</%text>

Since peripherals, especially those in device mode, are often operated in an interrupt driven way, the peripheral's core operating clock frequently must stay alive even if the processor is asleep.
This implies that in order for peripherals to completely support `wfi` clock gating, they must be split between functional clocks and bus clocks.

The bus clocks represent the software interface and can be turned off based on `wfi` gating, while the functional clocks should be kept running to ensure outside activity can be captured and interrupts created.
In this scenario, it is important to ensure the functional clocks are responsible for creating interrupts and not the bus clocks, as the latter may not be available during `wfi`.

This division may only be beneficial for peripherals where register and local fabric size is large relative to the functional component.

<%text>### Infrastructural Clock Group `wfi` Gating</%text>

This clock group matches `wfi` functionality well.
Most infrastructural components such as fabric, gaskets and memories, have no need to be clocked when the processor is idle.
Some components such as flash controller however would also need to be split into bus and functional halves to support long, background activities while the processor is idle.

However, there are additional complications.
In systems where the processor is not the only bus host, `wfi` can only be used as the software request and not final clock state decision.
Hardware driven requests, such as those coming from a `dma` or any peripheral driven bus host, would also need to be included as part of the equation.
Further, since it is possible hardware may issue requests at the boundary of a clock state changes, additional fabric gaskets would be required to protect hosts when destinations are temporarily clocked off.
The bus requests themselves thus become dynamic clock request signals to help enable components in its path.

There is thus a moderate design and high verification cost to supporting `wfi` gating for the infrastructural group.

<!-- BEGIN-FEATURE: CLKMGR.JITTER.ENABLE -->
<!-- BEGIN-FEATURE: CLKMGR.JITTER.REGWEN -->
<%text>### Clock Jitter</%text>
The main clock, running at 100 MHz in the assumed diagram above, drives the main crypto engines.
In order to protect the device from side channel analysis attacks, the main clock can be configured to add jitter at the source.
The jitter generation is expected to cause each clock cycle to be randomly reduced from the nominal frequency.
The clock manager can enable jitter, and can also lock jitter so that it cannot be disabled until the device is reset.
<!-- END-FEATURE: CLKMGR.JITTER.REGWEN -->
<!-- END-FEATURE: CLKMGR.JITTER.ENABLE -->

<%text>## Block Diagram</%text>

The following is a high level block diagram of the clock manager.

![Clock Manager Block Diagram](clkmgr_block_diagram.svg)

<%text>### Reset Domains</%text>

Since the function of the clock manager is tied closely into the power-up behavior of the device, the reset domain selection must also be purposefully done.
To ensure that default clocks are available for the [power manager to release resets and initialize memories](../../pwrmgr/doc/theory_of_operation.md#fast-clock-domain-fsm), the clock dividers inside the clock manager directly use `por` (power-on-reset) derived resets.
This ensures that the root clocks are freely running after power-up and its status can be communicated to the `pwrmgr` regardless of any other activity in the device.

The other functions inside the clock manager operate on the `life cycle reset` domain.
This ensures that other clock manager functions still release early relative to most functions in the system, and that a user or escalation initiated reset still restores the clock manager to a default clean slate.

The escalation reset restoration is especially important as the clock manager can generate fatal faults that lead to escalation.
If there were not a mechanism that allows escalation to clear the original fault, the system would simply remain in a faulted state until a user initiated a `por` event.

For a detailed breakdown between `por` and `life cycle` resets, please see the [reset manager](../../rstmgr/README.md).

The following diagram enhances the block diagram to illustrate the overall reset domains of the clock manager.
![Clock Manager Block Diagram](clkmgr_rst_domain.svg)

% if with_alert_handler:
<!-- BEGIN-FEATURE: CLKMGR.ALERT_HANDLER.CLOCK_STATUS -->
<%text>### Clock Gated Indications for Alert Handler</%text>

The alert handler needs to know the status of the various clock domains in the system to avoid false alert indications due to the ping mechanism.
To that end, the clock manager outputs a 4bit MuBi signal for each clock domain that indicates whether its clock is active.
For more information on this mechanism, see [alert handler documentation](../../alert_handler/doc/theory_of_operation.md#low-power-management-of-alert-channels).
<!-- END-FEATURE: CLKMGR.ALERT_HANDLER.CLOCK_STATUS -->
% endif

<%text>## Design Details</%text>

<%text>### Root Clock Gating and Interface with Power Manager</%text>

All clock groups except the power-up group run from gated source clocks.
The source clocks are gated off during low power states as controlled by the power manager.
When the power manager makes a clock enable request, the clock manager ensures all root clock gates are enabled before acknowledging.
Likewise, when the power manager makes a clock disable request, the clock manager ensures all root clock gates off disabled before acknowledging.

Note, the power manager's request to turn off clocks supersedes all other local controls in the clock manager.
This means even if a particular clock is turned on by the clock manager (for example a transactional unit that is ongoing or a peripheral that is enabled), the power manager requests will still turn clocks on / off at the root.

This makes it software's responsibility to ensure low power entry requests (which can only be initiated by software) do not conflict with any ongoing activities controlled by software.
For example, software should ensure that `aes` / `acc` activities have completed before initializing a low power entry process.

<%text>### Clock Division</%text>

Not all peripherals run at the full IO clock speed, hence the IO clock is divided down by 2x and 4x in normal operation.
This division ratio can be modified to 1x and 2x when switching to an external clock, since the external clock may be slower than the internal clock source.
See also [external clock switch support](#external-clock-switch-support).

The divided clock is not assumed to be synchronous with its source and is thus treated like another asynchronous branch.
Further, the clock dividers are hardwired and have no software control, this is to further ensure there are no simple paths for faulty or malicious software to tamper.

Note that for debug purposes, `ast` can also request a change in the clock division ratio via a dedicated hardware interface (`div_step_down_req_i`).

<%text>### Wait-for-Interrupt Support</%text>

As stated in [wait-for-interrupt gating](#wait-for-interrupt-wfi-gating), this design does not implement `wfi` gating.
It was left out because the benefits are marginal against the added complexity.
All `wfi CG` modules in the block diagram are drawn with dashed lines for this reason: they could be supported in theory, but are not built.

It may be added for future more complex systems where there is a need to tightly control infrastructural power consumption as a result from clocks.

<%text>### External Clock Switch Support</%text>

Clock manager supports the ability to request root clocks switch to an external clock.
There are two occasions where this is required:
-  Life cycle transition from `RAW` / `TEST_LOCKED*` to `TEST_UNLOCKED*` [states](../../../../ip/lc_ctrl/doc/theory_of_operation.md#clk_byp_req).
-  Software request for external clocks during normal functional mode.

% if ext_clk_bypass:
<!-- BEGIN-FEATURE: CLKMGR.LC_EXTCLK.SPEED -->
<%text>#### Life Cycle Requested External Clock</%text>

The life cycle controller only requests the io clock input to be switched.
When the life cycle controller requests external clock, a request signal `lc_clk_byp_req_i` is sent from `lc_ctrl` to `clkmgr`.
`clkmgr` then forwards the request to `ast` through `io_clk_byp_req_o`, which performs the actual clock switch and is acknowledged through `io_clk_byp_ack_i`.
When the clock switch is complete, the clock dividers are stepped down by a factor of 2 and the life cycle controller is acknowledged through `lc_clk_byp_ack_o`.

Note that this division factor change is done since the external clock is expected to be 48MHz while the nominal frequency of the internal clock is 96MHz.
I.e. this division factor change keeps the nominal frequencies of the div_2 and div_4 clocks stable at 48Mhz and 24MHz, respectively.
See [Clock Frequency Summary](#clock-frequency-summary) for more details.
<!-- END-FEATURE: CLKMGR.LC_EXTCLK.SPEED -->

<!-- BEGIN-FEATURE: CLKMGR.SW_EXTCLK.REGWEN -->
<!-- BEGIN-FEATURE: CLKMGR.SW_EXTCLK.HIGH_SPEED -->
<!-- BEGIN-FEATURE: CLKMGR.SW_EXTCLK.LOW_SPEED -->
<%text>#### Software Requested External Clocks</%text>

Unlike the life cycle controller, a software request for external clocks switches all clock sources to an external source.
Software request for external clocks is not always valid.
Software is only able to request for external clocks when hardware debug functions are [allowed](../../../../ip/lc_ctrl/doc/theory_of_operation.md#hw_debug_en).

When software requests the external clock switch, it also provides an indication how fast the external clock is through [`EXTCLK_CTRL.HI_SPEED_SEL`](registers.md#extclk_ctrl).
There are two supported clock speeds:
* High speed - external clock is close to nominal speeds (e.g. external clock is 96MHz and nominal frequency is 96MHz-100MHz)
* Low speed - external clock is half of nominal speeds (e.g. external clock is 48MHz and nominal frequency is 96MHz-100MHz)

When software requests external clock, the register bit [`EXTCLK_CTRL.SEL`](registers.md#extclk_ctrl) is written.
If hardware debug functions are allowed, the `clkmgr` sends a request signal `all_clk_byp_req_o` to `ast` and is acknowledged through `all_clk_byp_ack_i`.

If software requests a low speed external clock, at the completion of the switch, internal dividers are also stepped down.
When the divider is stepped down, a divide-by-4 clock becomes divide-by-2 clock , and a divide-by-2 becomes a divide-by-1 clock.

If software requests a high speed external clock, the dividers are kept as is.


Note, software external clock switch support is meant to be a debug / evaluation feature, and should not be used in conjunction with the clock frequency and timeout measurement features.
This is because if the clock frequency suddenly changes, the thresholds used for timeout / measurement checks will no longer apply.
There is currently no support in hardware to dynamically synchronize a threshold change to the expected frequency.
<!-- END-FEATURE: CLKMGR.SW_EXTCLK.REGWEN -->
<!-- END-FEATURE: CLKMGR.SW_EXTCLK.HIGH_SPEED -->
<!-- END-FEATURE: CLKMGR.SW_EXTCLK.LOW_SPEED -->

<%text>#### Clock Frequency Summary</%text>

The table below summarizes the valid modes and the settings required.

| Mode                                          | `lc_clk_byp_req_i` | `extclk_ctrl.sel`     | `extclk_ctrl.hi_speed_sel` | life cycle state               |
| --------------------------------------------- | ------------------ | --------------------- | -------------------------- | ------------------------------ |
| Life cycle in `RAW`, `TEST*` and `RMA` states | `lc_ctrl_pkg::On`  | `kMultiBitBool4False` | Don't care                 | Controlled by `lc_ctrl`        |
| Internal Clocks                               | `lc_ctrl_pkg::Off` | `kMultiBitBool4False` | Don't care                 | All                            |
| Software external high speed                  | `lc_ctrl_pkg::Off` | `kMultiBitBool4True`  | `kMultiBitBool4True`       | `TEST_UNLOCKED*`, `DEV`, `RMA` |
| Software external low speed                   | `lc_ctrl_pkg::Off` | `kMultiBitBool4True`  | `kMultiBitBool4False`      | `TEST_UNLOCKED*`, `DEV`, `RMA` |

The table below summarizes the frequencies in each mode.
This table assumes that the internal clock source is 96MHz.
This table also assumes that high speed external clock is 96MHz, while low speed external clock is 48MHz.

| Mode                         | External Clock Frequency | div_1_clock   | div_2_clock     | div_4_clock  |
| -------------                | ------------------------ | ------------- | --------------- | -------------|
| Internal Clocks              | Not applicable           | 96MHz         | 48MHz           | 24MHz        |
| Life cycle transition        | 48MHz                    | 48MHz         | 48MHz           | 24MHz        |
| Software external high speed | 96MHz                    | 96MHz         | 48MHz           | 24MHz        |
| Software external low speed  | 48MHz                    | 48MHz         | 48MHz           | 24MHz        |

As can be seen from the table, the external clock switch scheme prioritizes the stability of the divided clocks, while allowing the undivided clocks to slow down.
% endif

<!-- BEGIN-FEATURE: CLKMGR.MEAS_CTRL.REGWEN -->
<!-- BEGIN-FEATURE: CLKMGR.MEAS_CTRL.RG_SRC -->
<!-- BEGIN-FEATURE: CLKMGR.MEAS_CTRL.RECOV_ERR -->
<%text>### Clock Frequency Measurements</%text>

Clock manager can continuously measure root clock frequencies to see if any of the root clocks have deviated from the expected frequency.
This feature can be enabled through the various measurement control registers such as [`IO_MEAS_CTRL_SHADOWED`](registers.md#io_meas_ctrl_shadowed).

The root clocks, specifically the clocks supplied from `ast` and their divided variants, are constantly measured against the `always on clock` when this feature is enabled.
Software sets both an expected maximum and minimum cycle count for each measured clock.

Clock manager then counts the number of relevant root clock cycles in each always-on clock period.
A recoverable error is triggered if the resulting count does not fall between the programmed minimum and maximum counts.

The counts can be measured against a number of cycles of always on clock, depending on the clock ratios.
The minimal error that can be detected depends on the clock ratio between the measured clock and the always on clock, and on the cycles of the always on clock used to perform each measurement.
Assume a 24MHz clock and an always-on clock of 200KHz.
With a single always on clock cycle the minimal error detection is then 200KHz / 24MHz, or approximately 0.83%.
This means if the clock's actual value is between 23.8MHz and 24.2MHz, this deviation will not be detected.
Conversely, if the clock's natural operation has an error range wider than this resolution, the min / max counts must be adjusted to account for this error.

If the clock ratios are smaller it is necessary to configure the hardware to count over a suitable number of always on clock cycles in order to achieve a certain error detection.

Additionally, clock manager uses a time-out mechanism to see if any of the root clocks have stopped toggling for an extended period of time.
This is done by creating an artificial handshake between the root clock domain and the always on clock domain that must complete within a certain amount of time based on known clock ratios.
Based on the nature of the handshake and the margin window, the minimal timeout detection window is approximately 2-4 always on clock cycles.
If the root clock domain stops and resumes in significantly less time than this window, the time-out may not be detected.

There are three types of errors:
* Clock too fast error
* Clock too slow error
* Clock time-out error

Clock too fast is registered when the clock cycle count is greater than the software programmed max threshold.
Clock too slow is registered when the clock cycle count is less than the software programmed min threshold.
Clock time-out is registered when the clock stops toggling and the timeout threshold is reached.

As these are all software supplied values, the entire measurement control can be locked from further programming through [`MEASURE_CTRL_REGWEN`](registers.md#measure_ctrl_regwen).
<!-- END-FEATURE: CLKMGR.MEAS_CTRL.REGWEN -->
<!-- END-FEATURE: CLKMGR.MEAS_CTRL.RG_SRC -->
<!-- END-FEATURE: CLKMGR.MEAS_CTRL.RECOV_ERR -->
