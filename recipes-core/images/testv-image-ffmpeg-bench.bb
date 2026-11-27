require recipes-core/images/core-image-minimal.bb

SUMMARY = "A minimal image for benchmarking FFmpeg, e.g. built with different \
RISC-V tunes (DEFAULTTUNE) to compare them."

# ffmpeg has LICENSE_FLAGS = "commercial", so building this image needs
# LICENSE_FLAGS_ACCEPTED += "commercial_ffmpeg", e.g. from the
# meta-testv/ffmpeg-bench config fragment.
IMAGE_INSTALL += "ffmpeg-bench"

# For testimage's ssh-based tests (ffmpeg_bench).
IMAGE_FEATURES += "ssh-server-dropbear"

# qemu machines only build ext4.zst; the ffmpeg-bench workflow boots the raw
# ext4 under the k3-pico-itx-8gb's qemu (boardgarden's qemu-guest.yaml).
IMAGE_FSTYPES += "ext4"
