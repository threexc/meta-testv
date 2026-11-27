require recipes-core/images/core-image-minimal.bb

SUMMARY = "A minimal image for benchmarking FFmpeg, e.g. built with different \
RISC-V tunes (DEFAULTTUNE) to compare them."

# ffmpeg has LICENSE_FLAGS = "commercial", so building this image needs
# LICENSE_FLAGS_ACCEPTED += "commercial_ffmpeg" in local.conf.
IMAGE_INSTALL += "ffmpeg ffmpeg-bench-samples"
