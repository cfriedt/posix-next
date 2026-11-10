# SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
# SPDX-License-Identifier: Apache-2.0

"""What running a Linux command costs: the sample's measurement, read off the console."""

import re

from twister_harness import DeviceAdapter


def test_exec_cost(dut: DeviceAdapter):
    """fifty runs of /bin/true: none leaks a frame; the first reads the file, the rest find it"""
    lines = dut.readlines_until(regex='measure: done', timeout=400)
    text = '\n'.join(lines)
    shape = re.search(r'measure: (\d+) runs', text)
    times = re.search(r'measure: first (\d+) us, then (\d+) us mean \((\d+) min, (\d+) max\)', text)
    frames = re.search(r'measure: free frames (\d+) KiB before, (\d+) KiB after the first run, '
                       r'(\d+) KiB after (\d+) runs', text)
    assert shape and times and frames, text
    first, mean, low, high = (int(v) for v in times.groups())
    before, after_first, after_all, runs = (int(v) for v in frames.groups())
    assert runs == int(shape.group(1)), text
    # every run gives back what it took: the last leaves what the first left
    assert after_all == after_first, text
    # the executable's pages stay once no process runs it, and the next run finds them: the
    # file system's own where it lends them (tmpfs), the cache's otherwise; the fastest warm
    # run is the comparison, the mean is at the mercy of the host
    assert after_first <= before, text
    assert low < first, text
    print(f'first run {first} us, then {mean} us mean ({low}..{high}); '
          f'free frames {before} -> {after_first} -> {after_all} KiB over {runs} runs')
