# The sample records folder the tests read, made at test time in the build folder (rule 9: no video in the repository):
# a copy of samples/kayitlar and, in its sample trial, the kamera.mkv made now with ffmpeg. The video is the one that was in
# git until 6ea944f: 64 × 36, 48 frames at 30/s, frame n of luma 20 + 4n (grey: so a decoded frame tells its number),
# H.264 4:4:4 lossless (like the sim's stream) by libx264 with the settings written in that file. Its H.264 stream and
# every decoded frame are the same byte for byte; "bitexact" leaves out the container's random ids and version texts, so
# every run writes the same 2680 bytes (the old file: 2762 bytes, 44 of them random).
#   cmake -DSRC=<samples/kayitlar> -DDST=<records folder to make> -P make_sample_records.cmake
set(trial "denemeler/2026-11-28_02-11-31_tam_deneme")
find_program(FFMPEG ffmpeg)

if(NOT FFMPEG)
	message(FATAL_ERROR "ffmpeg bulunamadı: testlerin örnek videosu onunla yapılır. Kurulum: Autopilot'taki tez/env/VERSIONS.md, "
		"\"Geliştirme araçları (apt)\" (sudo apt install ffmpeg).")
endif()

file(REMOVE_RECURSE "${DST}")
file(MAKE_DIRECTORY "${DST}")
file(COPY "${SRC}/" DESTINATION "${DST}")
execute_process(COMMAND "${FFMPEG}" -nostdin -v error -y -f lavfi
		-i "color=c=black:s=64x36:r=30:d=1.6,format=yuv444p,geq=lum=20+4*N:cb=128:cr=128"
		-c:v libx264 -qp 0 -g 8 -bf 0 -threads 1 -fflags +bitexact -flags:v +bitexact "${DST}/${trial}/kamera.mkv"
	RESULT_VARIABLE rc)

if(NOT rc EQUAL 0)
	message(FATAL_ERROR "örnek video yazılamadı (ffmpeg çıkışı ${rc}): ${DST}/${trial}/kamera.mkv")
endif()

# the same trial with PX4's log (px4.ulg, rule 9: made here), apart: the records list keeps its trials
file(COPY "${DST}/${trial}" DESTINATION "${DST}/telemetri/denemeler")
execute_process(COMMAND python3 "${CMAKE_CURRENT_LIST_DIR}/make_ulog.py" "${DST}/telemetri/${trial}" RESULT_VARIABLE rc)

if(NOT rc EQUAL 0)
	message(FATAL_ERROR "örnek PX4 kaydı yazılamadı: ${DST}/telemetri/${trial}/px4.ulg")
endif()

file(SIZE "${DST}/${trial}/kamera.mkv" size)
message(STATUS "örnek kayıtlar: ${DST} (kamera.mkv ${size} bayt)")
