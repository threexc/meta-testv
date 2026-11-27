require recipes-core/images/core-image-minimal.bb

SUMMARY = "A minimal image for benchmarking FFmpeg, e.g. built with different \
RISC-V tunes (DEFAULTTUNE) to compare them."

# ffmpeg has LICENSE_FLAGS = "commercial", so building this image needs
# LICENSE_FLAGS_ACCEPTED += "commercial_ffmpeg", e.g. from the
# meta-testv/ffmpeg-bench config fragment.
IMAGE_INSTALL += "ffmpeg-bench"

# For testimage's ssh-based tests (ffmpeg_bench).
IMAGE_FEATURES += "ssh-server-dropbear"
