#
# SPDX-License-Identifier: MIT
#
"""Runs ffmpeg-bench (recipes-test/ffmpeg-bench) and stores the median times
of each benchmark in testresults.json under "ffmpegbench", for comparing
builds (e.g. DEFAULTTUNEs) with scripts/ffmpeg-bench-report."""

import statistics

from oeqa.core.decorator.depends import OETestDepends
from oeqa.runtime.case import OERuntimeTestCase
from oeqa.runtime.decorator.package import OEHasPackage


def parse(lines):
    """Lines of "bench <name> <utime> <rtime>" -> {name: {utime, rtime, runs}},
    with the median of each name's runs."""
    runs = {}
    for line in lines:
        f = line.split()
        if len(f) == 4 and f[0] == "bench":
            runs.setdefault(f[1], []).append((float(f[2]), float(f[3])))
    return {
        name: {
            "utime": statistics.median(u for u, _ in r),
            "rtime": statistics.median(t for _, t in r),
            "runs": r,
        }
        for name, r in runs.items()
    }


class FFmpegBenchTest(OERuntimeTestCase):
    @OETestDepends(["ssh.SSHTest.test_ssh"])
    @OEHasPackage(["ffmpeg-bench"])
    def test_ffmpeg_bench(self):
        runs = int(self.td.get("FFMPEG_BENCH_RUNS") or 3)
        status, output = self.target.run(f"ffmpeg-bench -n {runs}", timeout=None)
        self.assertEqual(status, 0, msg=output)
        benchmarks = parse(output.splitlines())
        self.assertTrue(benchmarks, msg=output)

        label = self.td.get("DEFAULTTUNE")
        if "--disable-asm" in (self.td.get("FFMPEG_BENCH_OECONF") or ""):
            label += "-noasm"
        self.extraresults = {
            "ffmpegbench": {
                "label": label,
                "tune_features": self.td.get("TUNE_FEATURES"),
                "benchmarks": benchmarks,
            }
        }
        for name, b in benchmarks.items():
            self.logger.info(f"{label} {name}: utime={b['utime']:.3f}s rtime={b['rtime']:.3f}s")
