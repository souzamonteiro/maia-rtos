# Installed Studio application partition, documented in docs/hardware/EVIDENCE.md.
file(SIZE "${IMAGE}" bytes)
math(EXPR remaining "0x140000 - ${bytes}")
if(remaining LESS 0)
    message(FATAL_ERROR "Tab5 image exceeds the installed partition (${bytes} bytes). Do not flash.")
endif()
message(STATUS "Tab5 image: ${bytes} bytes, ${remaining} bytes free")
