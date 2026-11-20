#!/usr/bin/env python3
# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

import argparse
import sys

import hjson
from mako.template import Template

from shared.control_flow import program_control_graph
from shared.decode import decode_elf
from shared.instruction_count_range import program_insn_count_range
'''
Compute the range of instruction counts for each ACC program mode, and
generate a header file with these ranges.
'''

UINT32_MAX = (1 << 32) - 1


def main() -> int:
    parser = argparse.ArgumentParser(description=(
        'Get the range of possible instruction counts for a top-level '
        'ACC program for various provided modes, storing the results in an '
        'auto-generated header. At runtime, one can read the instruction '
        'count register and make sure the values fall within the correct '
        'range to protect against certain fault injection attacks.'))
    parser.add_argument('--elf',
                        '-e',
                        metavar='FILE',
                        required=True,
                        type=str,
                        help='Read this file to determine instruction counts.')
    parser.add_argument('--hjsonfile',
                        '-j',
                        metavar='FILE',
                        required=True,
                        type=argparse.FileType('r'),
                        help='Read HJSON mode descriptions from this file.')
    parser.add_argument('--template',
                        '-t',
                        metavar='FILE',
                        required=True,
                        type=argparse.FileType('r'),
                        help='Read header template from this file.')
    parser.add_argument('--headerfile',
                        '-o',
                        metavar='FILE',
                        required=True,
                        type=argparse.FileType('w'),
                        help='Write output to this file.')
    parser.add_argument('--skip-insn-counts',
                        '-s',
                        action="store_true",
                        help='Skip static analysis for obtaining instruction '
                             'counts, replacing min counts with 0 and max '
                             'counts with UINT32_MAX. This is useful for '
                             'expediting development builds, but the resulting '
                             'header files should not be used in production.')

    args = parser.parse_args()

    # Read mode descriptions in.
    modes = hjson.load(args.hjsonfile)
    args.hjsonfile.close()

    insn_counts = []
    if args.skip_insn_counts:
        # If static analysis for instruction counts is skipped, set ranges as
        # wide as possible.
        insn_counts = [(mode, 0, UINT32_MAX) for mode in modes]
    else:
        # Otherwise, decode the program.
        program = decode_elf(args.elf)

        # Build the whole-program control-flow graph once; it is the same for every
        # mode and is expensive to construct.
        program_graph = program_control_graph(program)

        # Compute instruction count range.
        for mode in modes:
            exclude_symbols = mode.get("exclude_symbols", [])
            min_count, max_count = program_insn_count_range(
                program, mode.get("symbol"), exclude_labels=exclude_symbols,
                program_graph=program_graph)
            insn_counts.append((mode, min_count, max_count))

    # Write out the resulting filled header template.
    header = Template(args.template.read()).render(counts=insn_counts)

    # Leave a warning if static analysis for instruction counts was skipped.
    if args.skip_insn_counts:
        header = ('#pragma message "ACC instruction count checks disabled '
                  '(skip_insn_counts)"\n' + header)

    args.headerfile.write(header)
    args.headerfile.close()
    args.template.close()

    return 0


if __name__ == '__main__':
    sys.exit(main())
