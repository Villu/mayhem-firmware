# cmake -DBIN=<image.bin> -DMAX=<bytes> -P check_m4_image_size.cmake
#
# A baseband image is unpacked into portapack::memory::map::m4_code with no bounds
# check, and on a HackRF Pro shared_memory - the M0/M4 message queues - starts right
# behind it. MAX is M4_CODE_SIZE from "rules.cmake", the size memory_map.hpp is held
# to. The M4 linker script is given the whole bank, so a baseband that grows past the
# area would build cleanly and then corrupt the queues on the device. Fail the build
# instead.
file(SIZE "${BIN}" size)
if(size GREATER MAX)
	file(REMOVE "${BIN}")
	math(EXPR over "${size} - ${MAX}")
	message(FATAL_ERROR "${BIN}: ${size} bytes is ${over} over the ${MAX}-byte M4 code area")
endif()
