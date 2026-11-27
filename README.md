# meta-testv

Yocto-based testing distro for (meta-)riscv, because Poky is a reference.

meta-testv aims to provide custom image recipes and tests for validating RISC-V
profiles and core system functionality. It is intended to complement the
meta-riscv layer while keeping a very minimal footprint.

Canonical repository: [Forgejo](https://forgejo.baylibre.com/tgamblin/meta-testv)

Please see the corresponding sections below for details.

Dependencies
============

* URI: https://github.com/openembedded/openembedded-core
  * branch: master
  * revision: HEAD
  
* URI: https://github.com/openembedded/bitbake
  * branch: master
  * revision: HEAD

* URI: https://github.com/riscv/meta-riscv
  * branch: master
  * revision: HEAD

Contributing
============

Please open issues and submit patches via GitHub pull requests.

Usage
=====

Adding the meta-testv layer to your build
-----------------------------------------

Run: `bitbake-layers add-layer /path/to/meta-testv`

Setting up a build with bitbake-setup
-------------------------------------

A template is provided at `bitbake-registry/meta-testv-oe-master.conf.json`,
allowing selection of either `nodistro` or `testv`, along with the usual
meta-riscv MACHINEs.

For example:

```
bitbake-setup init --non-interactive \
  https://raw.githubusercontent.com/threexc/meta-testv/refs/heads/main/bitbake-registry/meta-testv-oe-master.conf.json \
  testv machine/k3-pico-itx distro/testv
```

Benchmarking FFmpeg across RISC-V tunes
---------------------------------------

`testv-image-ffmpeg-bench` contains FFmpeg and `ffmpeg-bench`, which times a
set of single-threaded decodes, encodes and scaling runs. The `ffmpeg_bench`
testimage case runs it and records the median times in testimage's
`testresults.json`. The `meta-testv/ffmpeg-bench` config fragment sets up
everything else (FFmpeg's commercial license flag, testimage under qemu with
slirp networking):

```
bitbake-config-build enable-fragment meta-testv/ffmpeg-bench
```

With `MACHINE = "qemuriscv64"`, build and test the image once per tune, and
again with FFmpeg's assembly disabled to compare compiler-generated code
alone. `DEFAULTTUNE` and `FFMPEG_BENCH_OECONF` are passed in from the
environment:

```
export BB_ENV_PASSTHROUGH_ADDITIONS="$BB_ENV_PASSTHROUGH_ADDITIONS DEFAULTTUNE FFMPEG_BENCH_OECONF"
for asm in "" --disable-asm; do
  for tune in riscv64gc rva20u64 rva22u64 rva23u64; do
    DEFAULTTUNE=$tune FFMPEG_BENCH_OECONF=$asm \
      bitbake testv-image-ffmpeg-bench -c testimage
  done
done
```

Then compare the results, with speed-ups relative to riscv64gc:

```
/path/to/meta-testv/scripts/ffmpeg-bench-report tmp/log/oeqa/testresults.json
```

runqemu uses the same `-cpu` (qemuriscv64's `QB_CPU`) for every tune. Under
TCG, the timings show how fast qemu emulates each build, not how fast real
hardware runs it. `FFMPEG_BENCH_RUNS` (default 3) sets how many times each
benchmark runs.

Maintainer(s)
=============

Trevor Gamblin <tgamblin@baylibre.com>
