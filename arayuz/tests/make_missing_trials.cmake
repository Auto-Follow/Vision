# Task group 12 (r6 N10): two trials whose route sections come from olaylar.txt but a file is missing, made at test
# time from the sample trial (no copy in git): <DST>/denemeler/2026-11-28_02-11-31_karesiz without kamera_kareler.csv
# and <DST>/denemeler/2026-11-28_02-11-31_gercegi_yok without gercek_degerler.csv.
# A third one, 2026-11-28_02-11-31_eksik_kareli, has every file, but its card says 907 of Gazebo's 16599 frames are
# not in the video (the counts of a real trial whose picture was 2.2 s behind its time list).
#   cmake -DSRC=<sample trial folder> -DDST=<records folder> -P make_missing_trials.cmake
file(REMOVE_RECURSE "${DST}")

foreach(pair "karesiz;kamera_kareler.csv" "gercegi_yok;gercek_degerler.csv")
	list(GET pair 0 name)
	list(GET pair 1 missing)
	set(trial "${DST}/denemeler/2026-11-28_02-11-31_${name}")
	file(MAKE_DIRECTORY "${trial}")
	file(GLOB files "${SRC}/*")

	foreach(f ${files})
		get_filename_component(base "${f}" NAME)

		if(NOT base STREQUAL missing)
			file(COPY "${f}" DESTINATION "${trial}")
		endif()
	endforeach()
endforeach()

set(trial "${DST}/denemeler/2026-11-28_02-11-31_eksik_kareli")
file(GLOB files "${SRC}/*")
file(COPY ${files} DESTINATION "${trial}")
file(READ "${trial}/deneme.yaml" card)
string(REPLACE "    kopya_kare: 0\n" "    kopya_kare: 0\n    gazebo_karesi: 16599\n    eksik_kare: 907\n" late "${card}")

if(late STREQUAL card)
	message(FATAL_ERROR "the sample card has no 'kopya_kare: 0' line to put the frame counts after")
endif()

file(WRITE "${trial}/deneme.yaml" "${late}")

file(MAKE_DIRECTORY "${DST}/karsilastirmalar")
