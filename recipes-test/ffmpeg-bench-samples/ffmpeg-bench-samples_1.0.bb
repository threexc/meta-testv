SUMMARY = "Video samples for benchmarking FFmpeg's decoders"
DESCRIPTION = "A few H.264, HEVC and VP9 streams from the FFmpeg FATE suite \
(https://fate-suite.ffmpeg.org), for timing FFmpeg's decoders on a target."
LICENSE = "LicenseRef-FATE-samples"
NO_GENERIC_LICENSE[FATE-samples] = "FATE-SAMPLES"
LIC_FILES_CHKSUM = "file://FATE-SAMPLES;md5=e51b926b3d9a36324bfe1f144616c15d"

FATE_URI = "https://fate-suite.ffmpeg.org"
SRC_URI = " \
    file://FATE-SAMPLES \
    ${FATE_URI}/h264/bbc2.sample.h264;name=h264 \
    ${FATE_URI}/hevc-conformance/DELTAQP_A_BRCM_4.bit;name=hevc \
    ${FATE_URI}/vp9-test-vectors/vp90-2-15-segkey_adpq.webm;name=vp9 \
"
SRC_URI[h264.sha256sum] = "dee16241ff793b3c5f6faaf2fe99dcae81abb3e377901dfc86b64748f2a62ae2"
SRC_URI[hevc.sha256sum] = "1274e3e308dfe684b38a88f8b3a2845b84f57492b0b02aaecbe5dc29ca8ed532"
SRC_URI[vp9.sha256sum] = "c402502113c173ce4ba827fa50e7f1c4cc657ad0c0893ee550c4ca82f497355b"

S = "${UNPACKDIR}"

inherit allarch

do_install() {
	install -d ${D}${datadir}/ffmpeg-bench
	install -m 0644 ${S}/bbc2.sample.h264 ${D}${datadir}/ffmpeg-bench/h264-1440x1080.h264
	install -m 0644 ${S}/DELTAQP_A_BRCM_4.bit ${D}${datadir}/ffmpeg-bench/hevc-1920x1080.hevc
	install -m 0644 ${S}/vp90-2-15-segkey_adpq.webm ${D}${datadir}/ffmpeg-bench/vp9-852x480.webm
}

FILES:${PN} = "${datadir}/ffmpeg-bench"
