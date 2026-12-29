# Tests of the interface: QtTest units and off-screen scenarios (the program itself with --senaryo). No hardware, no
# simulation, network only on 127.0.0.1 and on test ports (MAVLink 344xx, Vision status 356xx, PX4 bridge 366xx / 376xx,
# the chain's settings channel 386xx), never the real 14445/5610/5613/5612/5611.

find_package(Qt5 5.15 REQUIRED COMPONENTS Test)

# Samples that never go into the repository (rule 9: no video, no logs) are made at test time in the build folder
# (AF_MADE_DATA), by two setup tests the tests that read them require (CTest fixtures; "ctest -R <test>" runs them too):
#   make_mavlink_samples: samples/make_mavlink_samples.py writes the telemetry logs (.tlog) into mavlink/ with python3
#     from PATH and pymavlink 2.4.50 (the same as the existing tests' python3);
#   make_sample_records: a copy of samples/kayitlar into kayitlar/, its sample trial's kamera.mkv made with ffmpeg
#     (make_sample_records.cmake). Both write the same bytes at every run.
set(AF_MADE_DATA ${CMAKE_CURRENT_BINARY_DIR}/samples_made)
add_test(NAME make_mavlink_samples COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/samples/make_mavlink_samples.py
	${AF_MADE_DATA}/mavlink)
set_tests_properties(make_mavlink_samples PROPERTIES FIXTURES_SETUP mavlink_samples TIMEOUT 60
	ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1")
add_test(NAME make_sample_records COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/samples/kayitlar
	-DDST=${AF_MADE_DATA}/kayitlar -P ${CMAKE_CURRENT_SOURCE_DIR}/make_sample_records.cmake)
set_tests_properties(make_sample_records PROPERTIES FIXTURES_SETUP sample_records TIMEOUT 60)

function(af_unit_test name)
	add_executable(${name} ${name}.cpp)
	target_link_libraries(${name} PRIVATE af_core Qt5::Test)
	target_compile_options(${name} PRIVATE ${AF_WARNINGS})
	target_compile_definitions(${name} PRIVATE AF_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/samples"
		AF_MADE_DATA="${AF_MADE_DATA}")
	add_test(NAME ${name} COMMAND ${name})
	set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS unit)
endfunction()

af_unit_test(test_layout)
# task group 2: data sources, process finder, status
af_unit_test(test_mavlink)
set_tests_properties(test_mavlink PROPERTIES FIXTURES_REQUIRED mavlink_samples)
af_unit_test(test_status)
af_unit_test(test_processes)
af_unit_test(test_gz_topics)
# task group 3: camera, numbers, top view
af_unit_test(test_view)
# task group 4: sim controls
af_unit_test(test_sim_control)
# the playback's PX4 telemetry, read from the trial's px4.ulg
af_unit_test(test_flight_log)
# task group 5: pipeline, catalogue, settings channel
af_unit_test(test_pipeline)
# what goes in and out of every block, its live value checked against the card's format
af_unit_test(test_block_io)
# task group 5C: the SİM row live (/auto_follow/sim_durum)
af_unit_test(test_sim_blocks)
# task group 5B: the PX4 bridge's message, the Takip modu and Dron cards, the Follow Target request
af_unit_test(test_px4_bridge)
# task group 6: the records (trial folders, comparisons, disk, programs started from the panel)
af_unit_test(test_records)
set_tests_properties(test_records PROPERTIES FIXTURES_REQUIRED sample_records)
# task group 6B: playback of a trial (the recorded video's frames, the time line) and the comparison's result
af_unit_test(test_replay)
set_tests_properties(test_replay PROPERTIES FIXTURES_REQUIRED sample_records)
# task group 9: the health indicators against the Python reference implementation (samples/saglik) and pymavlink's
# frames
af_unit_test(test_health)
# task group 10: what made the window thread late, and a scenario's sample step without QML
af_unit_test(test_measure)
# task group 11: the review's findings (px4-commander's requests are never dropped silently)
af_unit_test(test_px4_command)
# task group 12: the sim's helpers the interface starts itself. One test per case, so that they run beside each other: its
# cases wait for real times (5 s after PX4). The cases are read from the source: a new one is never left out.
add_executable(test_sim_helpers test_sim_helpers.cpp)
target_link_libraries(test_sim_helpers PRIVATE af_core Qt5::Test)
target_compile_options(test_sim_helpers PRIVATE ${AF_WARNINGS})
target_compile_definitions(test_sim_helpers PRIVATE AF_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/samples")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS test_sim_helpers.cpp)
file(STRINGS test_sim_helpers.cpp cases REGEX "^\tvoid [A-Za-z0-9]+\\(\\);$")
foreach(line IN LISTS cases)
	string(REGEX REPLACE "^\tvoid ([A-Za-z0-9]+).*" "\\1" case "${line}")
	add_test(NAME test_sim_helpers_${case} COMMAND test_sim_helpers ${case})
	set_tests_properties(test_sim_helpers_${case} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS unit)
endforeach()
# the easy shutdown's order and times, and the signals (the whole window: scenario_stop_*, below)
af_unit_test(test_stop_all)
# The follow mode's AF_ settings (px4-param show / set / reset, the limits, the read-back) and "Kodu aç"'s files
af_unit_test(test_px4_params)
# task group 12: nothing runs on a destroyed object when the window closes (the readers' processes, the camera),
# and the close does not wait for the records' reading.
# One process per case: AddressSanitizer (derle_sina.sh asan_*) ends a process at its first fault, which would hide the
# cases after it.
add_executable(test_closing test_closing.cpp)
target_link_libraries(test_closing PRIVATE af_core Qt5::Test)
target_compile_options(test_closing PRIVATE ${AF_WARNINGS})
target_compile_definitions(test_closing PRIVATE AF_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/samples"
	AF_MADE_DATA="${AF_MADE_DATA}")
foreach(case IN ITEMS catalogueDestroyedWhileReading presetsDestroyedWhileReading setupCheckDestroyedWhileRunning
		blockFileDestroyedWhileReading recordsClosedWhileTheCardsAreRead recordsClosedWhileAFileDoesNotAnswer
		recordsWorkerLeftToTheProgramsEnd trialWorkerLeftToTheProgramsEnd flightLogReadToTheProgramsEnd
		cameraFrameFromAnotherThreadIsDrawn cameraFramesDoNotPileUp cameraItemsDestroyedWhileFramesArrive)
	add_test(NAME test_closing_${case} COMMAND test_closing ${case})
	set_tests_properties(test_closing_${case} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60 LABELS unit)
endforeach()
set_tests_properties(test_closing_recordsClosedWhileTheCardsAreRead test_closing_recordsClosedWhileAFileDoesNotAnswer
	test_closing_recordsWorkerLeftToTheProgramsEnd test_closing_trialWorkerLeftToTheProgramsEnd
	test_closing_flightLogReadToTheProgramsEnd PROPERTIES FIXTURES_REQUIRED sample_records)

# One scenario run: a layout file in the work folder, its own output folder, test ports, Gazebo not listened to, the
# GZ_PARTITION af_sinama, processes from a fake /proc tree (samples/proc_*: no real process is ever seen) and the logs of
# started programs in the work folder; a stand-in Autopilot folder and "true" as the terminal "Simi aç" opens.
# The ports are below Linux's ephemeral range (32768–60999): in it any program's outgoing socket could hold one of them.
# af_scenario(<test name> <scenario file> <layout file> <port offset> [extra arguments...])
# Every run starts with no layout file (fresh_layout.sh), so "ctest --repeat" runs a scenario again as it ran the first
# time; af_scenario_after starts from a copy of another scenario's layout file instead. AF_RUNNER (a stand-in program
# and its arguments, ending with "--"), when set, starts the interface and works beside it.
set(AF_WORK ${CMAKE_CURRENT_BINARY_DIR}/work)
function(af_scenario name file ini offset)
	if(DEFINED AF_LAYOUT_SAMPLE)
		set(from ${AF_LAYOUT_SAMPLE})
	elseif(DEFINED AF_LAYOUT_FROM)
		set(from ${AF_WORK}/${AF_LAYOUT_FROM})
	else()
		set(from -)
	endif()
	# two scenarios on one offset fail now and then, when they run at the same time: refused here
	get_property(owner GLOBAL PROPERTY AF_OFFSET_${offset})
	if(owner)
		message(FATAL_ERROR "${name}: port offset ${offset} is ${owner}'s")
	endif()
	set_property(GLOBAL PROPERTY AF_OFFSET_${offset} ${name})
	math(EXPR mav "24445 + ${offset}")
	math(EXPR vis "25610 + ${offset}")
	math(EXPR brg "26613 + ${offset}")
	math(EXPR req "27612 + ${offset}")
	math(EXPR cmd "28611 + ${offset}")
	add_test(NAME ${name}
		COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/fresh_layout.sh ${AF_WORK}/${ini} ${from}
			${AF_RUNNER} $<TARGET_FILE:auto-follow-arayuz> --senaryo ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/${file} --gz-yok
			--duzen ${AF_WORK}/${ini} --cikti ${AF_WORK}/${name} --mavlink-port ${mav} --durum-port ${vis}
			--kopru-port ${brg} --kopru-istek 127.0.0.1:${req} --ayar-adresi 127.0.0.1:${cmd}
			--gunluk-klasoru ${AF_WORK}/${name}/gunluk --proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_empty
			--autopilot ${CMAKE_CURRENT_SOURCE_DIR}/samples/autopilot --terminal true --zincir-komutu true
			--preset-klasoru ${CMAKE_CURRENT_SOURCE_DIR}/samples/presets
			--kayit-klasoru ${AF_MADE_DATA}/kayitlar
			--gazebo-kayitlari ${AF_MADE_DATA}/kayitlar/gz_log
			--kayit-komutu ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_sim_kayit
			--ozet-komutu ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_ozet
			--karsilastir-komutu ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_karsilastir ${ARGN})
	set_tests_properties(${name} PROPERTIES
		ENVIRONMENT "QT_QPA_PLATFORM=offscreen;AUTO_FOLLOW_PORTAL_KAPALI=1;GZ_PARTITION=af_sinama;GZ_IP=127.0.0.1"
		TIMEOUT 90 LABELS scenario)
	set_property(GLOBAL APPEND PROPERTY AF_SCENARIO_TESTS ${name})
endfunction()

# A scenario with the chain's side as well: samples/bin/sahte_zincir.py starts the interface, sends it the status packets
# and answers its requests by the rules file (samples/zincir/<rules>); "@CALISMA@" in the arguments is its work folder.
# af_chain_scenario(<test name> <rules file> <scenario file> <layout file> <port offset> [extra arguments...])
function(af_chain_scenario name rules file ini offset)
	set(AF_RUNNER ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_zincir.py ${CMAKE_CURRENT_SOURCE_DIR}/samples/zincir/${rules}
		--uretilen ${AF_MADE_DATA} --)
	af_scenario(${name} ${file} ${ini} ${offset} ${ARGN})
endfunction()

# the same with the chain's work folder given ("@CALISMA@" is then <work>, kept after the run)
function(af_chain_scenario_in name rules work file ini offset)
	set(AF_RUNNER ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_zincir.py ${CMAKE_CURRENT_SOURCE_DIR}/samples/zincir/${rules}
		--uretilen ${AF_MADE_DATA} --calisma ${work} --)
	af_scenario(${name} ${file} ${ini} ${offset} ${ARGN})
endfunction()

# a scenario that goes on from the layout file another scenario left (<from layout file>, that scenario a fixture of this
# one): every run starts from a copy of it in <layout file>, never from what an earlier run of this one saved
# af_scenario_after(<test name> <from layout file> <scenario file> <layout file> <port offset> [extra arguments...])
function(af_scenario_after name from file ini offset)
	set(AF_LAYOUT_FROM ${from})
	af_scenario(${name} ${file} ${ini} ${offset} ${ARGN})
endfunction()

# a scenario that starts from a layout file kept in samples/duzen (one an earlier version of the interface saved): every
# run starts from a copy of it in <layout file>
# af_scenario_from_sample(<test name> <sample layout file> <scenario file> <layout file> <port offset> [extra arguments...])
function(af_scenario_from_sample name sample file ini offset)
	set(AF_LAYOUT_SAMPLE ${CMAKE_CURRENT_SOURCE_DIR}/samples/duzen/${sample})
	af_scenario(${name} ${file} ${ini} ${offset} ${ARGN})
endfunction()

# a scenario that needs a layout file of its own from a previous run: clean it first (af_scenario does so at every run
# now; this test stays for the branches that still call it and for a first run's order)
function(af_clean name ini)
	add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} -E rm -f ${AF_WORK}/${ini})
	set_tests_properties(${name} PROPERTIES FIXTURES_SETUP ${name})
endfunction()

# task group 1: panels and layout
af_clean(clean_defaults defaults.ini)
af_scenario(scenario_defaults defaults.json defaults.ini 1 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_defaults PROPERTIES FIXTURES_REQUIRED clean_defaults)

af_clean(clean_real real_mode.ini)
af_scenario(scenario_real_mode real_mode.json real_mode.ini 2 --kip gercek --boyut 1920x1080)
set_tests_properties(scenario_real_mode PROPERTIES FIXTURES_REQUIRED clean_real)

# closed with ×, the program closes; the next opening reads the same file (scenario_reopen_2 uses reopen_1's file)
af_clean(clean_reopen reopen.ini)
af_scenario(scenario_reopen_1 reopen_1.json reopen.ini 3 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_reopen_1 PROPERTIES FIXTURES_REQUIRED clean_reopen FIXTURES_SETUP reopen)
af_scenario_after(scenario_reopen_2 reopen.ini reopen_2.json reopen_2.ini 4 --boyut 1920x1080)
set_tests_properties(scenario_reopen_2 PROPERTIES FIXTURES_REQUIRED reopen)

af_clean(clean_small small_screen.ini)
af_scenario(scenario_small_screen small_screen.json small_screen.ini 5 --kip sim --boyut 1366x768)
set_tests_properties(scenario_small_screen PROPERTIES FIXTURES_REQUIRED clean_small)

af_clean(clean_help help_settings.ini)
af_scenario(scenario_help_settings help_settings.json help_settings.ini 6 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_help_settings PROPERTIES FIXTURES_REQUIRED clean_help)

# task group 2: the Durum lamp group with made-up MAVLink (pymavlink bytes), Vision status and a fake /proc
af_clean(clean_status_connected status_connected.ini)
af_scenario(scenario_status_connected status_connected.json status_connected.ini 7 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_sim)
set_tests_properties(scenario_status_connected PROPERTIES FIXTURES_REQUIRED clean_status_connected)
# the found PX4 (-i 28: system 29) is not MAVLink's vehicle; its system id set by hand: no warning
af_clean(clean_px4_other px4_other.ini)
af_scenario(scenario_px4_other px4_other.json px4_other.ini 33 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_px4_28)
set_tests_properties(scenario_px4_other PROPERTIES FIXTURES_REQUIRED clean_px4_other)
af_clean(clean_px4_hand_set px4_hand_set.ini)
af_scenario(scenario_px4_hand_set px4_hand_set.json px4_hand_set.ini 34 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_px4_28_hand_set)
set_tests_properties(scenario_px4_hand_set PROPERTIES FIXTURES_REQUIRED clean_px4_hand_set)
# PX4 rewrites its parameter file in place (O_TRUNC): a scan that reads it empty does not put
# "Başka araç" out (a stand-in PX4 empties the file of a copy of proc_px4_28 for 2 s, then writes it back)
set(AF_RUNNER python3 ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/parametre_yaziliyor.py ${AF_WORK}/proc_px4_half_file --)
af_scenario(scenario_px4_half_file px4_half_file.json px4_half_file.ini 76 --kip sim --boyut 1920x1080
	--proc-kok ${AF_WORK}/proc_px4_half_file)
unset(AF_RUNNER)

af_clean(clean_status_no_qgc status_no_qgc.ini)
af_scenario(scenario_status_no_qgc status_no_qgc.json status_no_qgc.ini 8 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_status_no_qgc PROPERTIES FIXTURES_REQUIRED clean_status_no_qgc)
# Durum's details as a desktop menu: the pointer reaches the buttons
# below the lamp; a click pins, Esc, a click outside and a second click close
af_clean(clean_status_popup_hover status_popup_hover.ini)
af_scenario(scenario_status_popup_hover status_popup_hover.json status_popup_hover.ini 115 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_status_popup_hover PROPERTIES FIXTURES_REQUIRED clean_status_popup_hover)
# (O2): an action button closes them, as a menu's item; a click on a row does not
af_clean(clean_status_popup_action status_popup_action.ini)
af_scenario(scenario_status_popup_action status_popup_action.json status_popup_action.ini 116 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_status_popup_action PROPERTIES FIXTURES_REQUIRED clean_status_popup_action)

# task group 3: no picture says where it should come from; "✎ Düzenle"'s choice is kept with the layout
af_clean(clean_numbers numbers.ini)
af_scenario(scenario_numbers_1 numbers_1.json numbers.ini 9 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_numbers_1 PROPERTIES FIXTURES_REQUIRED clean_numbers FIXTURES_SETUP numbers)
af_scenario_after(scenario_numbers_2 numbers.ini numbers_2.json numbers_2.ini 10 --boyut 1366x768)
set_tests_properties(scenario_numbers_2 PROPERTIES FIXTURES_REQUIRED numbers)

# task group 4: "Simi aç", the mode menu, the keyboard; the orphan Gazebo warning
af_clean(clean_sim_controls sim_controls.ini)
af_scenario(scenario_sim_controls sim_controls.json sim_controls.ini 11 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_sim_controls PROPERTIES FIXTURES_REQUIRED clean_sim_controls)

af_clean(clean_sim_orphan sim_orphan.ini)
af_scenario(scenario_sim_orphan sim_orphan.json sim_orphan.ini 12 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_gz_alone)
set_tests_properties(scenario_sim_orphan PROPERTIES FIXTURES_REQUIRED clean_sim_orphan)
# task group 12 (the end-to-end trial): opened after QGC, no mode list: the menu and Durum say why, not "not built"
af_clean(clean_modes_not_asked modes_not_asked.ini)
af_scenario(scenario_modes_not_asked modes_not_asked.json modes_not_asked.ini 105 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_modes_not_asked PROPERTIES FIXTURES_REQUIRED clean_modes_not_asked)
# task group 12: in the sim the PX4 bridge asks for PX4's mode list on its own link (m06 Adım 62); used when
# QGC's did not come (opened after QGC), only for the PX4 shown, never in real flight
af_clean(clean_bridge_modes bridge_modes.ini)
af_scenario(scenario_bridge_modes bridge_modes.json bridge_modes.ini 120 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_bridge_modes PROPERTIES FIXTURES_REQUIRED clean_bridge_modes)
af_clean(clean_bridge_modes_not_used bridge_modes_not_used.ini)
af_scenario(scenario_bridge_modes_not_used bridge_modes_not_used.json bridge_modes_not_used.ini 121 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_bridge_modes_not_used PROPERTIES FIXTURES_REQUIRED clean_bridge_modes_not_used)
af_clean(clean_bridge_modes_real bridge_modes_real.ini)
af_scenario(scenario_bridge_modes_real bridge_modes_real.json bridge_modes_real.ini 122 --kip gercek --boyut 1920x1080)
set_tests_properties(scenario_bridge_modes_real PROPERTIES FIXTURES_REQUIRED clean_bridge_modes_real)
# task group 12: in the sim Hedef bilgisi counts Follow Target's position (sim_konum_paylas) as well as the
# direction senders; while following, the active mode's missing input is orange. Real flight is not changed.
af_clean(clean_target_position target_position.ini)
af_scenario(scenario_target_position target_position.json target_position.ini 130 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_konum)
set_tests_properties(scenario_target_position PROPERTIES FIXTURES_REQUIRED clean_target_position)
af_clean(clean_target_none target_none.ini)
af_scenario(scenario_target_none target_none.json target_none.ini 131 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_target_none PROPERTIES FIXTURES_REQUIRED clean_target_none)
af_clean(clean_target_direction_only target_direction_only.ini)
af_scenario(scenario_target_direction_only target_direction_only.json target_direction_only.ini 132 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_sim)
set_tests_properties(scenario_target_direction_only PROPERTIES FIXTURES_REQUIRED clean_target_direction_only)
af_clean(clean_target_real target_real.ini)
af_scenario(scenario_target_real target_real.json target_real.ini 133 --kip gercek --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_konum)
set_tests_properties(scenario_target_real PROPERTIES FIXTURES_REQUIRED clean_target_real)

# task group 5: the pipeline from a status version 2 packet, a block's details, the narrow window
af_clean(clean_pipeline pipeline.ini)
af_scenario(scenario_pipeline pipeline.json pipeline.ini 13 --kip sim --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
set_tests_properties(scenario_pipeline PROPERTIES FIXTURES_REQUIRED clean_pipeline)
# Pikselden yön's cross with every status packet, one picture
af_clean(clean_cross_single cross_single.ini)
af_scenario(scenario_cross_single cross_single.json cross_single.ini 30 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_cross_single PROPERTIES FIXTURES_REQUIRED clean_cross_single)

af_clean(clean_pipeline_small pipeline_small.ini)
af_scenario(scenario_pipeline_small pipeline_small.json pipeline_small.ini 14 --kip sim --boyut 1366x768
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
set_tests_properties(scenario_pipeline_small PROPERTIES FIXTURES_REQUIRED clean_pipeline_small)

# task group 5: presets and start, the model file check and request, active mode's confirmation
af_clean(clean_chain_controls chain_controls.ini)
af_scenario(scenario_chain_controls chain_controls.json chain_controls.ini 15 --kip sim --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision)
set_tests_properties(scenario_chain_controls PROPERTIES FIXTURES_REQUIRED clean_chain_controls)
# the chain's answers to "model", "kip" and "kayit" in Olaylar, the refusals in yellow
af_clean(clean_chain_answers chain_answers.ini)
af_chain_scenario(scenario_chain_answers retler.json chain_answers.json chain_answers.ini 35 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_chain --kayit-klasoru @CALISMA@/kayitlar
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision)
set_tests_properties(scenario_chain_answers PROPERTIES FIXTURES_REQUIRED clean_chain_answers)
# task group 12: bindings that follow the process finder. A sim_kayit started in a terminal counts as a recording
# before denemeler/aktif and stops counting when it ends; the processes come and go in the stand-in chain's work folder
af_clean(clean_record_terminal record_terminal.ini)
af_chain_scenario(scenario_record_terminal kayit_terminal.json record_terminal.json record_terminal.ini 60 --kip sim
	--boyut 1920x1080 --proc-kok @CALISMA@/proc --kayit-klasoru @CALISMA@/kayitlar)
set_tests_properties(scenario_record_terminal PROPERTIES FIXTURES_REQUIRED clean_record_terminal)
# another program on the interface's three ports (offset 483: MAVLink 24928, Vision 26093, the bridge 27096): each one said
af_clean(clean_ports_busy ports_busy.ini)
set(AF_RUNNER ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/dolu_portlar.py 24928 26093 27096 --)
af_scenario(scenario_ports_busy ports_busy.json ports_busy.ini 483 --kip sim --boyut 1920x1080)
unset(AF_RUNNER)
set_tests_properties(scenario_ports_busy PROPERTIES FIXTURES_REQUIRED clean_ports_busy)
# Gazebo died under a running PX4: said in Durum, with Simi kapat; the processes come and go as above
af_clean(clean_sim_gazebo_died sim_gazebo_died.ini)
af_chain_scenario(scenario_sim_gazebo_died gazebo_durdu.json sim_gazebo_died.json sim_gazebo_died.ini 482 --kip sim
	--boyut 1920x1080 --proc-kok @CALISMA@/proc)
set_tests_properties(scenario_sim_gazebo_died PROPERTIES FIXTURES_REQUIRED clean_sim_gazebo_died)
# a chain started in a terminal is asked to record into each trial folder, the second recording's too
af_clean(clean_record_second record_second.ini)
af_chain_scenario(scenario_record_second kayit_iki.json record_second.json record_second.ini 61 --kip sim
	--boyut 1920x1080 --proc-kok @CALISMA@/proc --kayit-klasoru @CALISMA@/kayitlar)
set_tests_properties(scenario_record_second PROPERTIES FIXTURES_REQUIRED clean_record_second)
# task group 12: a chain the finder sees after the trial folder is asked too, once its channel is open and
# once per chain process and folder; a chain that already records there is not asked
af_clean(clean_record_late_chain record_late_chain.ini)
af_chain_scenario(scenario_record_late_chain kayit_gec_zincir.json record_late_chain.json record_late_chain.ini 95
	--kip sim --boyut 1920x1080 --proc-kok @CALISMA@/proc --kayit-klasoru @CALISMA@/kayitlar)
set_tests_properties(scenario_record_late_chain PROPERTIES FIXTURES_REQUIRED clean_record_late_chain)
# not asked: a link left by a crashed sim_kayit, a playback; a stopped chain's last packet is not the new chain's
af_clean(clean_record_ask_guards record_ask_guards.ini)
af_chain_scenario(scenario_record_ask_guards kayit_korumalari.json record_ask_guards.json record_ask_guards.ini 97
	--kip sim --boyut 1920x1080 --proc-kok @CALISMA@/proc --kayit-klasoru @CALISMA@/kayitlar)
set_tests_properties(scenario_record_ask_guards PROPERTIES FIXTURES_REQUIRED clean_record_ask_guards)
# the recording ended: a chain that still writes into that trial is asked to leave it, once
af_clean(clean_record_end record_end.ini)
af_chain_scenario(scenario_record_end kayit_sonu.json record_end.json record_end.ini 205 --kip sim --boyut 1920x1080
	--proc-kok @CALISMA@/proc --kayit-klasoru @CALISMA@/kayitlar)
set_tests_properties(scenario_record_end PROPERTIES FIXTURES_REQUIRED clean_record_end)
# the chain does not answer it: one yellow event, the record stays where it is, the next recording is asked again
af_clean(clean_record_end_silent record_end_silent.ini)
af_chain_scenario(scenario_record_end_silent kayit_sonu_cevapsiz.json record_end_silent.json record_end_silent.ini 207
	--kip sim --boyut 1920x1080 --proc-kok @CALISMA@/proc --kayit-klasoru @CALISMA@/kayitlar)
set_tests_properties(scenario_record_end_silent PROPERTIES FIXTURES_REQUIRED clean_record_end_silent)
# not asked: a chain that ended with the recording (the simulation closed), the window closed during a recording
af_clean(clean_record_end_closed record_end_closed.ini)
af_chain_scenario(scenario_record_end_closed kayit_sonu_kapali.json record_end_closed.json record_end_closed.ini 206
	--kip sim --boyut 1920x1080 --proc-kok @CALISMA@/proc --kayit-klasoru @CALISMA@/kayitlar)
set_tests_properties(scenario_record_end_closed PROPERTIES FIXTURES_REQUIRED clean_record_end_closed)
# the mode changes while a recording ends: asked once, for the ended trial only
af_clean(clean_record_end_mode record_end_mode.ini)
af_chain_scenario(scenario_record_end_mode kayit_sonu_kip.json record_end_mode.json record_end_mode.ini 222 --kip sim
	--boyut 1920x1080 --proc-kok @CALISMA@/proc --kayit-klasoru @CALISMA@/kayitlar)
set_tests_properties(scenario_record_end_mode PROPERTIES FIXTURES_REQUIRED clean_record_end_mode)
# task group 12 (zb's runningPreset gap): a chain restarted with another preset shows the new preset before its first
# packet
af_clean(clean_preset_restart preset_restart.ini)
af_chain_scenario(scenario_preset_restart zincir_yeniden.json preset_restart.json preset_restart.ini 96 --kip sim
	--boyut 1920x1080 --proc-kok @CALISMA@/proc)
set_tests_properties(scenario_preset_restart PROPERTIES FIXTURES_REQUIRED clean_preset_restart)
# m12 (sim started again): the chain leaves active mode by itself (a sim started again): a warning line in Olaylar
# with the reason and what to do; the interface's own Shadow mode, Durdur and a new chain write none, a request from
# elsewhere an information line, the same return is written once
af_clean(clean_chain_mode_return chain_mode_return.ini)
af_chain_scenario(scenario_chain_mode_return kip_donusu.json chain_mode_return.json chain_mode_return.ini 420 --kip sim
	--boyut 1920x1080 --proc-kok @CALISMA@/proc)
set_tests_properties(scenario_chain_mode_return PROPERTIES FIXTURES_REQUIRED clean_chain_mode_return)


# task group 5C: the SİM row live from recorded /auto_follow/sim_durum messages (sk's trial), its cards
af_clean(clean_sim_blocks sim_blocks.ini)
af_scenario(scenario_sim_blocks sim_blocks.json sim_blocks.ini 16 --kip sim --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
set_tests_properties(scenario_sim_blocks PROPERTIES FIXTURES_REQUIRED clean_sim_blocks)

# every card's input and output with its live value, the arrows' lamp; Vision's real cards (this
# repository's config/bloklar) with the samples of Autopilot's
af_clean(clean_block_io block_io.ini)
af_scenario(scenario_block_io block_io.json block_io.ini 380 --kip sim --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/../../config/bloklar --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
set_tests_properties(scenario_block_io PROPERTIES FIXTURES_REQUIRED clean_block_io)
# the plain card: every card, closed and with Ayrıntılar open, has no cut or shortened text in the narrowest window
af_clean(clean_block_plain_narrow block_plain_narrow.ini)
af_scenario(scenario_block_plain_narrow block_plain_narrow.json block_plain_narrow.ini 480 --kip sim --boyut 1380x724
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/../../config/bloklar --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
set_tests_properties(scenario_block_plain_narrow PROPERTIES FIXTURES_REQUIRED clean_block_plain_narrow)
# the closed card: the input follows the running option, a refused AF_LOS says why, "Kendi .py dosyam"
# opens the new block box
af_clean(clean_block_closed_card block_closed_card.ini)
af_scenario(scenario_block_closed_card block_closed_card.json block_closed_card.ini 481 --kip sim --boyut 1380x724
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/../../config/bloklar --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
set_tests_properties(scenario_block_closed_card PROPERTIES FIXTURES_REQUIRED clean_block_closed_card)
# the closed card's warnings: each one hidden by mistake fails here; the real flight's card names its own carrier
af_clean(clean_block_closed_warnings block_closed_warnings.ini)
af_scenario(scenario_block_closed_warnings block_closed_warnings.json block_closed_warnings.ini 484 --kip sim --boyut 1380x724
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/../../config/bloklar --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
set_tests_properties(scenario_block_closed_warnings PROPERTIES FIXTURES_REQUIRED clean_block_closed_warnings)
af_clean(clean_block_closed_real block_closed_real.ini)
af_scenario(scenario_block_closed_real block_closed_real.json block_closed_real.ini 485 --kip gercek --boyut 1380x724
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/../../config/bloklar --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
set_tests_properties(scenario_block_closed_real PROPERTIES FIXTURES_REQUIRED clean_block_closed_real)

# block card fixes: the port the card writes is the one listened on, arrow 5 of a chain that stopped, a paused
# sim's Takip modu and Dron cards ("durdu · son değerler")
af_clean(clean_block_card_fixes block_card_fixes.ini)
af_scenario(scenario_block_card_fixes block_card_fixes.json block_card_fixes.ini 415 --kip sim --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/../../config/bloklar --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
set_tests_properties(scenario_block_card_fixes PROPERTIES FIXTURES_REQUIRED clean_block_card_fixes)

# block cards after the review of 14.12: arrow 5 in a paused sim, the card's GİRDİ → ÇIKTI heading, the parameters'
# line on path C (px4-listener)
af_clean(clean_block_card_review block_card_review.ini)
af_scenario(scenario_block_card_review block_card_review.json block_card_review.ini 416 --kip sim --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/../../config/bloklar --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
set_tests_properties(scenario_block_card_review PROPERTIES FIXTURES_REQUIRED clean_block_card_review)

# a paused sim's Vision cards: the chain sends its status every second with a null frame rate: not "canlı"
af_clean(clean_block_card_no_frame block_card_no_frame.ini)
af_scenario(scenario_block_card_no_frame block_card_no_frame.json block_card_no_frame.ini 417 --kip sim --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/../../config/bloklar --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
set_tests_properties(scenario_block_card_no_frame PROPERTIES FIXTURES_REQUIRED clean_block_card_no_frame)

# task group 5B: the Takip modu and Dron cards from made-up PX4 bridge messages (m06 Adım 52a schema)
af_clean(clean_follow_card follow_card.ini)
af_scenario(scenario_follow_card follow_card.json follow_card.ini 17 --kip sim --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
set_tests_properties(scenario_follow_card PROPERTIES FIXTURES_REQUIRED clean_follow_card)

# task group 6: the records panel from stand-in trial folders, the record button with a stand-in sim_kayit
af_clean(clean_records records.ini)
af_scenario(scenario_records records.json records.ini 18 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_sim)
set_tests_properties(scenario_records PROPERTIES FIXTURES_REQUIRED clean_records)
# task group 1B: the views (Uçuş, Bloklar, Kayıtlar, Kurulum); views_2 opens views_1's file again
af_clean(clean_views views.ini)
af_scenario(scenario_views_1 views_1.json views.ini 20 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_views_1 PROPERTIES FIXTURES_REQUIRED clean_views FIXTURES_SETUP views_1)
af_scenario_after(scenario_views_2 views.ini views_2.json views_2.ini 21 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_views_2 PROPERTIES FIXTURES_REQUIRED views_1)
# task group 5D: the preset's state and Kaydet / Farklı kaydet / Geri al, new blocks (git's presets and one's own)
af_clean(clean_new_block new_block.ini)
af_scenario(scenario_new_block new_block.json new_block.ini 23 --kip sim --boyut 1920x1080
	--preset-klasoru ${CMAKE_CURRENT_SOURCE_DIR}/samples/presets_own)
set_tests_properties(scenario_new_block PROPERTIES FIXTURES_REQUIRED clean_new_block)
# a template's copy edited outside the interface: its card follows at "Tak" (stand-in reader)
af_clean(clean_block_template block_template.ini)
af_chain_scenario(scenario_block_template sablon.json block_template.json block_template.ini 36 --kip sim --boyut 1920x1080
	--vision-klasoru ${CMAKE_CURRENT_SOURCE_DIR}/samples/okuyucu
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision)
set_tests_properties(scenario_block_template PROPERTIES FIXTURES_REQUIRED clean_block_template)
# task group 4B: the setup check and the route check (m06's own, stand-ins in samples/autopilot/tez/sim)
af_clean(clean_setup_route setup_route.ini)
af_scenario(scenario_setup_route setup_route.json setup_route.ini 24 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_setup_route PROPERTIES FIXTURES_REQUIRED clean_setup_route)
# task group 9: health (the link quality in the strip, Durum's items, the Sağlık tab)
af_clean(clean_health health.ini)
af_scenario(scenario_health health.json health.ini 22 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_health PROPERTIES FIXTURES_REQUIRED clean_health)
# task group 6B: playback (a made-up status with the "oynatma" field), the time line, the comparison's progress and result
af_clean(clean_replay replay.ini)
af_scenario(scenario_replay replay.json replay.ini 19 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_replay PROPERTIES FIXTURES_REQUIRED clean_replay)
# task group 10: a live comparison's "A | B" in the camera panel (made-up statuses with karsilastirma.son, a sample frame)
# real flight's Batarya with PX4's warning level, Batarya and Telsiz grey when the link is gone
af_clean(clean_real_battery real_battery.ini)
af_scenario(scenario_real_battery real_battery.json real_battery.ini 26 --kip gercek --boyut 1920x1080)
set_tests_properties(scenario_real_battery PROPERTIES FIXTURES_REQUIRED clean_real_battery)
# real flight's Telsiz from the worse of the two fade margins (the drone's side weak, in the noise, unknown)
af_clean(clean_real_radio real_radio.ini)
af_scenario(scenario_real_radio real_radio.json real_radio.ini 29 --kip gercek --boyut 1920x1080)
set_tests_properties(scenario_real_radio PROPERTIES FIXTURES_REQUIRED clean_real_radio)
# a battery value older than 5 s while the link is there says so, but not "bağlantı yok"
af_clean(clean_real_battery_stale real_battery_stale.ini)
af_scenario(scenario_real_battery_stale real_battery_stale.json real_battery_stale.ini 51 --kip gercek --boyut 1920x1080)
set_tests_properties(scenario_real_battery_stale PROPERTIES FIXTURES_REQUIRED clean_real_battery_stale)
# task group 11 (E, L): a playback's ground truth box, losses and ULog from the recording; a comparison only on its
# trial
af_clean(clean_review_replay review_replay.ini)
af_scenario(scenario_review_replay review_replay.json review_replay.ini 27 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_review_replay PROPERTIES FIXTURES_REQUIRED clean_review_replay)
# a playback's moment with no row of the recording (the CSV ends before the video): never the live sim
af_clean(clean_replay_no_row replay_no_row.ini)
af_scenario(scenario_replay_no_row replay_no_row.json replay_no_row.ini 50 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_replay_no_row PROPERTIES FIXTURES_REQUIRED clean_replay_no_row)
# the end of a playback is no loss of the target; a live loss still counts (real flight mode: the chain's)
af_clean(clean_replay_end_loss replay_end_loss.ini)
af_scenario(scenario_replay_end_loss replay_end_loss.json replay_end_loss.ini 52 --kip gercek --boyut 1920x1080)
set_tests_properties(scenario_replay_end_loss PROPERTIES FIXTURES_REQUIRED clean_replay_end_loss)
# The purple box's place in a full-size picture. truth_box_tool makes the trial
# with a 2304 × 1296 kamera.mkv in the build folder (never in the repository: rule 9), the stand-in chain plays it, the
# scenario takes the window's picture, truth_box_tool checks the box's pixels there (and that a moved box would fail);
# the video is deleted at the end.
add_executable(truth_box_tool truth_box_tool.cpp)
target_link_libraries(truth_box_tool PRIVATE af_core)
target_compile_options(truth_box_tool PRIVATE ${AF_WARNINGS})
target_compile_definitions(truth_box_tool PRIVATE AF_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/samples")
set(AF_TRUTH_BOX ${AF_WORK}/truth_box)
add_test(NAME clean_truth_box COMMAND ${CMAKE_COMMAND} -E rm -rf ${AF_TRUTH_BOX} ${AF_WORK}/scenario_truth_box_full_size
	${AF_WORK}/truth_box.ini)
add_test(NAME make_truth_box_video COMMAND truth_box_tool make ${AF_TRUTH_BOX}/kayitlar)
af_chain_scenario_in(scenario_truth_box_full_size oynatma_tam_boy.json ${AF_TRUTH_BOX} truth_box_full_size.json
	truth_box.ini 37 --kip sim --boyut 1920x1080 --kayit-klasoru ${AF_TRUTH_BOX}/kayitlar)
add_test(NAME check_truth_box COMMAND truth_box_tool check
	${AF_WORK}/scenario_truth_box_full_size/ekran/mor_kutu_tam_boy.png 1500 700 1640 1050)
add_test(NAME remove_truth_box_video COMMAND ${CMAKE_COMMAND} -E rm -rf ${AF_TRUTH_BOX})
set_tests_properties(clean_truth_box PROPERTIES FIXTURES_SETUP truth_box_clean)
set_tests_properties(make_truth_box_video PROPERTIES FIXTURES_REQUIRED truth_box_clean FIXTURES_SETUP truth_box_video
	TIMEOUT 60 LABELS scenario)
set_tests_properties(scenario_truth_box_full_size PROPERTIES FIXTURES_REQUIRED truth_box_video FIXTURES_SETUP truth_box_shot)
set_tests_properties(check_truth_box PROPERTIES FIXTURES_REQUIRED "truth_box_video;truth_box_shot" TIMEOUT 60 LABELS scenario)
set_tests_properties(remove_truth_box_video PROPERTIES FIXTURES_CLEANUP truth_box_video)
# a playback's cross and A | B belong to the frame the video shows
af_clean(clean_cross_replay cross_replay.ini)
af_scenario(scenario_cross_replay cross_replay.json cross_replay.ini 32 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_cross_replay PROPERTIES FIXTURES_REQUIRED clean_cross_replay)
# a playback's boxes (İnsanı bul, Hedefi seç, Modelin gördüğü) and the purple box belong to the
# frame the video shows
af_scenario(scenario_boxes_replay boxes_replay.json boxes_replay.ini 75 --kip sim --boyut 1920x1080)
# the bar of a gauge and its mark stay under the grey line in the low cards of the default layout (92 px); a high card's
# places are as they were
af_scenario(scenario_gauge_bar gauge_bar.json gauge_bar.ini 525 --kip sim --boyut 1920x1080)
# task group 12: in a playback the purple box is of the picture's moment: the frame's time less the delay the status
# tells (60, 100, 0 ms and none: no fixed number)
af_scenario(scenario_truth_box_delay truth_box_delay.json truth_box_delay.ini 175 --kip sim --boyut 1920x1080)
# the take-off check warns only when the motors never ran and nothing else was sent after it
# (a stand-in px4-commander that takes 0.8 s for a take-off, in a stand-in Autopilot folder made at test time)
add_test(NAME make_takeoff_watch_autopilot COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_px4_commander
	-DDST=${AF_WORK}/autopilot_takeoff_watch -P ${CMAKE_CURRENT_SOURCE_DIR}/make_commander_autopilot.cmake)
set_tests_properties(make_takeoff_watch_autopilot PROPERTIES FIXTURES_SETUP takeoff_watch_autopilot)
af_clean(clean_takeoff_watch takeoff_watch.ini)
af_scenario(scenario_takeoff_watch takeoff_watch.json takeoff_watch.ini 65 --kip sim --boyut 1920x1080
	--autopilot ${AF_WORK}/autopilot_takeoff_watch)
set_tests_properties(scenario_takeoff_watch PROPERTIES FIXTURES_REQUIRED "clean_takeoff_watch;takeoff_watch_autopilot")
# with no trial playing or chosen, the card does not call the last comparison another trial's
af_clean(clean_compare_no_trial compare_no_trial.ini)
af_scenario(scenario_compare_no_trial compare_no_trial.json compare_no_trial.ini 66 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_compare_no_trial PROPERTIES FIXTURES_REQUIRED clean_compare_no_trial)
# a playback beside a running sim: no card, box or panel shows the live sim's value (the PX4 bridge's, the SİM row's)
af_scenario(scenario_replay_no_live replay_no_live.json replay_no_live.ini 462 --kip sim --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
# a chain that is silent for a moment (a slow frame) keeps the playback open; a missing GStreamer plugin is named
af_scenario(scenario_replay_short_silence replay_short_silence.json replay_short_silence.ini 468 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_chain)
set(AF_RUNNER ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/gst_eklentisiz.sh ${AF_WORK}/gst_eklentisiz gstvideoparsersbad)
af_scenario(scenario_replay_missing_plugin replay_missing_plugin.json replay_missing_plugin.ini 469 --kip sim --boyut 1920x1080)
# no H.264 decoder at all (every plugin with one hidden: libav's avdec_h264, OpenH264, VA-API, Vulkan, NVIDIA, V4L2)
set(AF_RUNNER ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/gst_eklentisiz.sh ${AF_WORK}/gst_cozucusuz
	gstlibav,gstopenh264,gstva,gstvaapi,gstvulkan,gstnvcodec,gstv4l2codecs)
af_scenario(scenario_replay_missing_decoder replay_missing_decoder.json replay_missing_decoder.ini 472 --kip sim --boyut 1920x1080)
unset(AF_RUNNER)
# a trial whose sections come from olaylar.txt but kamera_kareler.csv or gercek_degerler.csv is
# missing says so on the time line and in the card (the two trials are copies of the sample one, made at test time)
add_test(NAME make_missing_trials COMMAND ${CMAKE_COMMAND}
	-DSRC=${AF_MADE_DATA}/kayitlar/denemeler/2026-11-28_02-11-31_tam_deneme
	-DDST=${AF_WORK}/kayitlar_missing_file -P ${CMAKE_CURRENT_SOURCE_DIR}/make_missing_trials.cmake)
set_tests_properties(make_missing_trials PROPERTIES FIXTURES_SETUP missing_trials FIXTURES_REQUIRED sample_records)
af_clean(clean_replay_missing_file replay_missing_file.ini)
af_scenario(scenario_replay_missing_file replay_missing_file.json replay_missing_file.ini 67 --kip sim --boyut 1920x1080
	--kayit-klasoru ${AF_WORK}/kayitlar_missing_file)
set_tests_properties(scenario_replay_missing_file PROPERTIES FIXTURES_REQUIRED "clean_replay_missing_file;missing_trials")
# task group 11 (the stutter of Bloklar's first show): Qt says "material shaders prepared" for every shader it makes ready;
# none may come after the first click on Bloklar (a run without OpenGL makes none and passes)
af_clean(clean_first_show first_show.ini)
af_scenario(scenario_first_show first_show.json first_show.ini 28 --kip sim --boyut 1920x1080
	--ornek-kare ${CMAKE_CURRENT_SOURCE_DIR}/samples/kamera/ornek_kare.jpg)
set_tests_properties(scenario_first_show PROPERTIES FIXTURES_REQUIRED clean_first_show
	ENVIRONMENT "QT_QPA_PLATFORM=offscreen;AUTO_FOLLOW_PORTAL_KAPALI=1;GZ_PARTITION=af_sinama;GZ_IP=127.0.0.1;QT_LOGGING_RULES=qt.scenegraph.time.compilation=true"
	FAIL_REGULAR_EXPRESSION "ILK_GOSTERIM_BASLADI.*material shaders prepared")
af_clean(clean_compare_ab compare_ab.ini)
af_scenario(scenario_compare_ab compare_ab.json compare_ab.ini 25 --kip sim --boyut 1920x1080
	--ornek-kare ${CMAKE_CURRENT_SOURCE_DIR}/samples/kamera/ornek_kare.jpg)
set_tests_properties(scenario_compare_ab PROPERTIES FIXTURES_REQUIRED clean_compare_ab)
# a live A | B's two directions with every status packet
af_clean(clean_cross_compare cross_compare.ini)
af_scenario(scenario_cross_compare cross_compare.json cross_compare.ini 31 --kip sim --boyut 1920x1080
	--ornek-kare ${CMAKE_CURRENT_SOURCE_DIR}/samples/kamera/ornek_kare.jpg)
set_tests_properties(scenario_cross_compare PROPERTIES FIXTURES_REQUIRED clean_cross_compare)
# task group 12: real flight's Batarya on a slow radio (SYS_STATUS every 6.5 s) stays as it is; grey only
# when it stops for 3 times its interval (at least 5 s), "bağlantı yok" only when the heartbeat stops too
af_clean(clean_battery_interval battery_interval.ini)
af_scenario(scenario_battery_interval battery_interval.json battery_interval.ini 80 --kip gercek --boyut 1920x1080)
set_tests_properties(scenario_battery_interval PROPERTIES FIXTURES_REQUIRED clean_battery_interval)
# task group 12: one PX4 over USB and a radio at once (QGC forwards both links): Bağlantı counts each link apart
af_clean(clean_two_links two_links.ini)
af_scenario(scenario_two_links two_links.json two_links.ini 81 --kip gercek --boyut 1920x1080)
set_tests_properties(scenario_two_links PROPERTIES FIXTURES_REQUIRED clean_two_links)
# The texts of two vehicles, the shown one silent, two with one number
af_clean(clean_two_vehicles two_vehicles.ini)
af_scenario(scenario_two_vehicles two_vehicles.json two_vehicles.ini 53 --kip gercek --boyut 1920x1080)
set_tests_properties(scenario_two_vehicles PROPERTIES FIXTURES_REQUIRED clean_two_vehicles)
# task group 12: an old link quality is grey between 3 s (no heartbeat) and 10 s (0 %), never green
af_clean(clean_link_silent link_silent.ini)
af_scenario(scenario_link_silent link_silent.json link_silent.ini 54 --kip gercek --boyut 1920x1080)
set_tests_properties(scenario_link_silent PROPERTIES FIXTURES_REQUIRED clean_link_silent)
# task group 12: which PX4 is shown follows the mode. Real flight: QGC's rule only, the first vehicle stays
# shown while silent (a SITL first heard meanwhile is not shown); the sim: a PX4 first heard after the shown one fell
# silent takes its place. The mode reaches the decoder from the window (--kip, the top bar's switch)
af_clean(clean_vehicle_rule_real vehicle_rule_real.ini)
af_scenario(scenario_vehicle_rule_real vehicle_rule_real.json vehicle_rule_real.ini 90 --kip gercek --boyut 1920x1080)
set_tests_properties(scenario_vehicle_rule_real PROPERTIES FIXTURES_REQUIRED clean_vehicle_rule_real)
af_clean(clean_vehicle_rule_sim vehicle_rule_sim.ini)
af_scenario(scenario_vehicle_rule_sim vehicle_rule_sim.json vehicle_rule_sim.ini 91 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_vehicle_rule_sim PROPERTIES FIXTURES_REQUIRED clean_vehicle_rule_sim)
# task group 12: the sim's helpers (sim_px4_kopru, sim_kutu_paylas, sim_konum_paylas) start with "Simi aç" (one
# started from a terminal is not started again) and stop when that sim closes; the cards start and stop them; nothing in
# real flight. Stand-in helpers (samples/bin/sahte_sim_*); a fake /proc tree that changes on the scenario's word
# (samples/bin/sahte_surecler.py: PX4 comes and goes)
set(AF_HELPERS --kopru-komutu ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_sim_px4_kopru
	--kutu-komutu ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_sim_kutu_paylas
	--konum-komutu ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_sim_konum_paylas)
set(AF_RUNNER python3 ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_surecler.py ${AF_WORK}/proc_yardimci_canli
	${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_yardimci --)
af_scenario(scenario_helpers_sim_open helpers_sim_open.json helpers_sim_open.ini 110 --kip sim --boyut 1920x1080
	--proc-kok ${AF_WORK}/proc_yardimci_canli ${AF_HELPERS})
# the sim closed and "Simi aç" again at once: the closed sim's helpers stop, the new sim gets its own
set(AF_RUNNER python3 ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_surecler.py ${AF_WORK}/proc_yardimci_yeniden
	${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_yardimci --)
af_scenario(scenario_helpers_sim_reopened helpers_sim_reopened.json helpers_sim_reopened.ini 308 --kip sim
	--boyut 1920x1080 --proc-kok ${AF_WORK}/proc_yardimci_yeniden ${AF_HELPERS})
unset(AF_RUNNER)
af_scenario(scenario_helpers_cards helpers_cards.json helpers_cards.ini 111 --kip sim --boyut 1920x1011
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot
	--kopru-komutu ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_sim_px4_kopru --kutu-komutu yok_boyle_bir_komut_af
	--konum-komutu ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_yardimci_hata)
af_scenario(scenario_helpers_real helpers_real.json helpers_real.ini 112 --kip gercek --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot
	${AF_HELPERS})
# task group 12: m06's short commands the interface starts (sim_kayit, ozet, karsilastir) are found as the sim's
# helpers are: on PATH, else in ~/.local/bin (kur.sh's folder; an interface opened from the menu may have a PATH without
# it); none there: Olaylar says to run kur.sh. A home folder of its own with stand-ins under names found nowhere else.
set(AF_RUNNER sh ${CMAKE_CURRENT_SOURCE_DIR}/local_bin_home.sh ${AF_WORK}/home_local_bin ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin)
af_scenario(scenario_local_bin_found local_bin_found.json local_bin_found.ini 125 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_sim --kayit-komutu af_sahte_sim_kayit --ozet-komutu af_sahte_ozet
	--karsilastir-komutu af_sahte_karsilastir)
unset(AF_RUNNER)
af_scenario(scenario_local_bin_missing local_bin_missing.json local_bin_missing.ini 126 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_sim --kayit-komutu af_yok_sim_kayit_sr --ozet-komutu af_yok_ozet_sr
	--karsilastir-komutu af_yok_karsilastir_sr)
# task group 12: sim_px4_kopru runs but has sent nothing yet (it waits for PX4): the Takip modu and Dron cards, the
# box and Mod ▾ say "no message from the bridge", not "the bridge does not run" (the card's DURUM says it runs)
af_scenario(scenario_bridge_silent bridge_silent.json bridge_silent.ini 127 --kip sim --boyut 1920x1011
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot
	--kopru-komutu ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_sim_px4_kopru)
# task group 12: "Simi aç"'s "Gazebo penceresi" box: off at every opening (HEADLESS=1, PX4's own switch), the line
# shown is the line run, and the terminal runs it in an interactive bash (~/.bashrc's NVIDIA PRIME exports reach the sim)
af_scenario(scenario_sim_open_gazebo_window sim_open_gazebo_window.json sim_open_gazebo_window.ini 140 --kip sim
	--boyut 1920x1080)
# "Simi aç"'s camera size: 1920×1080 by default (the real camera, no prefix), 2304×1296 as
# KAMERA_BOYUTU=2304x1296 after INSAN_BOYU; back to 1920×1080 at every opening, as the height
af_scenario(scenario_sim_open_camera sim_open_camera.json sim_open_camera.ini 271 --kip sim --boyut 1920x1080)
# task group 12: Arayüz ölçeği (Ayarlar; QGC's UI Scaling): the saved scale (samples/olcek: 125 %) draws the whole
# window larger when the interface opens; --olcek and QT_SCALE_FACTOR win over it; "Uygula" saves the choice and opens
# the interface again with its own arguments (a stand-in restarter, checked by restart_check.sh: no second interface).
# The four views must fit at 100, 125 and 150 % in the size a 1920×1080 screen gives (without Ubuntu's top bar); the
# scaled windows are not pictured: Qt 5.15's off-screen platform draws them cut (their item sizes are right).
add_test(NAME make_scale_layout COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/samples/olcek/olcek_125.ini
	${AF_WORK}/olcek_125_kaynak.ini)
set_tests_properties(make_scale_layout PROPERTIES FIXTURES_SETUP scale_layout)
af_scenario_after(scenario_ui_scale_saved olcek_125_kaynak.ini ui_scale_saved.json ui_scale_saved.ini 150 --kip sim
	--boyut 1920x1048)
set(AF_RUNNER sh ${CMAKE_CURRENT_SOURCE_DIR}/restart_check.sh ${AF_WORK}/ui_scale_choice_yeniden.txt
	${AF_WORK}/ui_scale_choice.ini uiScale=150 --)
af_scenario(scenario_ui_scale_choice ui_scale_choice.json ui_scale_choice.ini 151 --kip sim --boyut 1920x1048
	--yeniden-baslatici ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_yeniden_baslat)
unset(AF_RUNNER)
af_scenario_after(scenario_ui_scale_command olcek_125_kaynak.ini ui_scale_command.json ui_scale_command.ini 152 --kip sim
	--boyut 1920x1048 --olcek 150)
af_scenario_after(scenario_ui_scale_environment olcek_125_kaynak.ini ui_scale_environment.json ui_scale_environment.ini 153
	--kip sim --boyut 1920x1080)
set_property(TEST scenario_ui_scale_environment APPEND PROPERTY ENVIRONMENT QT_SCALE_FACTOR=0.9)
set_tests_properties(scenario_ui_scale_saved scenario_ui_scale_command scenario_ui_scale_environment PROPERTIES
	FIXTURES_REQUIRED scale_layout)
# the interface fits the window: no text or button is cut or lies over another one, no text is smaller than 13
# pixels and no more texts end in "…" than before the texts grew, in the four views, Durum, the menus, Yardım, "Simi aç"
# and the record window; a little under the smallest size the scale leaves (UiScale::kMinWidth × kMinHeight; the smallest
# window is a few points narrower), and in a maximised window on 1366 × 768 (drawn at 95 %) and 1920 × 1080
set(AF_FIT 170)
foreach(size 1370x724 1437x732 1854x1011)
	af_scenario(scenario_ui_fit_${size} ui_fit.json ui_fit_${size}.ini ${AF_FIT} --kip sim --boyut ${size})
	math(EXPR AF_FIT "${AF_FIT} + 1")
endforeach()
# the scale and the smallest window with one and with several screens
af_unit_test(test_ui_scale)
add_test(NAME font_check COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/font_check.sh ${CMAKE_CURRENT_SOURCE_DIR}/../qml)
# a saved scale that does not fit the screen is made smaller when the interface opens. Off screen there is no screen
# to fit: AUTO_FOLLOW_EKRAN gives its room, as the interface itself does when it starts again with a smaller scale.
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/samples_made/olcek_175.ini "[settings]\nuiScale=175\n")
add_test(NAME make_scale_layout_175 COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_BINARY_DIR}/samples_made/olcek_175.ini
	${AF_WORK}/olcek_175_kaynak.ini)
set_tests_properties(make_scale_layout_175 PROPERTIES FIXTURES_SETUP scale_layout_175)
af_scenario_after(scenario_ui_scale_fits_1920 olcek_175_kaynak.ini ui_scale_fits_1920.json ui_scale_fits_1920.ini 173 --kip sim
	--boyut 1920x1008)
set_property(TEST scenario_ui_scale_fits_1920 APPEND PROPERTY ENVIRONMENT AUTO_FOLLOW_EKRAN=1920x1048)
af_scenario_after(scenario_ui_scale_fits_1366 olcek_175_kaynak.ini ui_scale_fits_1366.json ui_scale_fits_1366.ini 174 --kip sim
	--boyut 1366x696)
set_property(TEST scenario_ui_scale_fits_1366 APPEND PROPERTY ENVIRONMENT AUTO_FOLLOW_EKRAN=1366x736)
set_tests_properties(scenario_ui_scale_fits_1920 scenario_ui_scale_fits_1366 PROPERTIES FIXTURES_REQUIRED scale_layout_175)
set_property(TEST scenario_ui_scale_choice APPEND PROPERTY ENVIRONMENT AUTO_FOLLOW_EKRAN=1920x1048)
# the top view's texts (drawn on a Canvas, so no_cut does not see them): the words on the camera's ground area
# lie over no other text, in the smallest window and a maximised one
af_scenario(scenario_top_view_labels_small top_view_labels.json top_view_labels_small.ini 180 --kip sim --boyut 1380x724)
af_scenario(scenario_top_view_labels_large top_view_labels.json top_view_labels_large.ini 181 --kip sim --boyut 1854x1011)
# the chain's live settings (delay, every Nth, seen share) by a slider in the card; a refusal under it
af_chain_scenario(scenario_chain_sliders_large ayar_kaydirici.json chain_sliders.json chain_sliders_large.ini 306 --kip sim --boyut 1854x1011)
af_chain_scenario(scenario_chain_sliders_small ayar_kaydirici.json chain_sliders.json chain_sliders_small.ini 307 --kip sim --boyut 1437x732)
# Kareyi kaydet: a PNG of the picture, its place in Olaylar
af_scenario(scenario_camera_save camera_save.json camera_save.ini 305 --kip sim --boyut 1437x732
	--ornek-kare ${CMAKE_CURRENT_SOURCE_DIR}/samples/kamera/ornek_kare.jpg --kayit-klasoru ${AF_WORK}/kayitlar_camera_save)
# the way the person still has to walk
af_scenario(scenario_top_view_route top_view_route.json top_view_route.ini 304 --kip sim --boyut 1854x1011
	--rota-klasoru ${CMAKE_CURRENT_SOURCE_DIR}/samples/rotalar)
# no text of the top view lies over another: the person, the mode's estimate, the shared position, the speed request
af_scenario(scenario_top_view_overlap_small top_view_overlap.json top_view_overlap_small.ini 183 --kip sim --boyut 1380x724)
af_scenario(scenario_top_view_overlap_large top_view_overlap.json top_view_overlap_large.ini 184 --kip sim --boyut 1854x1011)
# the Active mode confirmation says the follow is interrupted only in AUTO FOLLOW (Follow Target does not use the
# chain's direction)
af_scenario(scenario_active_mode_text active_mode_text.json active_mode_text.ini 182 --kip sim --boyut 1920x1080)
af_scenario(scenario_mode_button mode_button.json mode_button.ini 270 --kip sim --boyut 1920x1080)
# task group 12: what the terminal could do and the interface could not (eks's list, 1-3).
# Konum kaynağı's "Konum hatası": Gerçekçi (~3 m) = sim_konum_paylas --seed 1, Hatasız = --hata 0; a change restarts
# the running helper with Ctrl+C, a helper that does not run only starts with it next time
af_scenario(scenario_position_error position_error.json position_error.ini 160 --kip sim --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot
	--konum-komutu ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_sim_konum_paylas)
# the interface opened again while a sim_konum_paylas of another start runs: the buttons show what that one
# tells (ayarlar.hata), "bilinmiyor" when it tells nothing; while following a change asks first
af_scenario(scenario_position_error_running position_error_running.json position_error_running.ini 185 --kip sim --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot
	--konum-komutu ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_sim_konum_paylas
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_konum)
# the record window's optional "Amaç": sim_kayit <name> --amac "<text>", nothing when it is empty
af_scenario(scenario_record_purpose record_purpose.json record_purpose.ini 161 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_sim)
# the terminal line the record window and the event show, copied, gives the purpose as it was typed
set(AF_RUNNER sh ${CMAKE_CURRENT_SOURCE_DIR}/terminal_line_check.sh "5 \"hizli\" $HOME `date` it's a\\b !x <b>k</b>"
	${AF_WORK}/scenario_record_purpose_terminal/gunluk --)
af_scenario(scenario_record_purpose_terminal record_purpose_terminal.json record_purpose_terminal.ini 190 --kip sim
	--boyut 1920x1080 --proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_sim)
unset(AF_RUNNER)
# a menu button's tip is not over the menu it opened
af_scenario(scenario_menu_tips menu_tips.json menu_tips.ini 195 --kip sim --boyut 1920x1080)
# the replay and preset questions say that the follow mode asks for Hold only in AUTO FOLLOW
af_scenario(scenario_replay_preset_text replay_preset_text.json replay_preset_text.ini 196 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_chain)
# a text that does not fit is read whole in its tip: the follower's name in Kayıtlar, the person's height in Rota
af_scenario(scenario_record_tips record_tips.json record_tips.ini 197 --kip sim --boyut 1920x1080)
af_scenario(scenario_route_height_tip_small route_height_tip.json route_height_tip_small.ini 198 --kip sim --boyut 1437x732)
af_scenario(scenario_route_height_tip_large route_height_tip.json route_height_tip_large.ini 199 --kip sim --boyut 1920x1080)
# Rota's Hız (Rotadaki gibi / Yürüyüş / Koşu / Özel), what the plugin tells is shown; in a large and a small window
af_scenario(scenario_route_speed route_speed.json route_speed.ini 300 --kip sim --boyut 1920x1080)
af_scenario(scenario_route_speed_small route_speed.json route_speed_small.ini 301 --kip sim --boyut 1437x732)
# Rota: the time left, a start inside a section, the own routes and the shapes (in a HOME of the test)
foreach(size IN ITEMS large small)
	set(home ${AF_WORK}/route_shapes_${size}_ev)
	file(MAKE_DIRECTORY ${home}/auto-follow-rotalar)
	file(WRITE ${home}/auto-follow-rotalar/benim.txt "bolum ilk\ngit 13 0 1.4\nbolum son\ngit 20 5 1.4\n")
	if(size STREQUAL large)
		af_scenario(scenario_route_shapes_large route_shapes.json route_shapes_large.ini 302 --kip sim --boyut 1920x1080
			--rota-klasoru ${CMAKE_CURRENT_SOURCE_DIR}/samples/rotalar)
	else()
		af_scenario(scenario_route_shapes_small route_shapes.json route_shapes_small.ini 303 --kip sim --boyut 1437x732
			--rota-klasoru ${CMAKE_CURRENT_SOURCE_DIR}/samples/rotalar)
	endif()
	set_property(TEST scenario_route_shapes_${size} APPEND PROPERTY ENVIRONMENT "HOME=${home}")
endforeach()
# Kayıtlar: "Takip analizini aç" (af_log_analiz.txt, which ozet writes) only for one selected trial that has it
af_scenario(scenario_records_takip_analizi records_takip_analizi.json records_takip_analizi.ini 162 --kip sim --boyut 1920x1080)

# the speed request on the arrow Takip modu -> Dron, through the window (a unit test alone missed that QML did
# not give Dron's message): the flying mode's, no number when Takip modu does not fly, in a playback and in real flight
af_scenario(scenario_speed_request_arrow speed_request_arrow.json speed_request_arrow.ini 200 --kip sim --boyut 1920x1080)
af_scenario(scenario_speed_request_arrow_real speed_request_arrow_real.json speed_request_arrow_real.ini 201 --kip gercek
	--boyut 1920x1080)
# the bridge tells "stopped" (the sim paused, PX4 closed) and keeps sending the last values: not shown as live
af_scenario(scenario_speed_request_arrow_stopped speed_request_arrow_stopped.json speed_request_arrow_stopped.ini 202 --kip sim
	--boyut 1920x1080)
# on the screen, the bridge's messages through its port. No estimate in AUTO FOLLOW (null): no cross and
# no distance in the top view, "—" in the cards; the estimate back: shown again
af_scenario(scenario_estimate_missing estimate_missing.json estimate_missing.ini 220 --kip sim --boyut 1920x1080)
# the bridge tells "stopped": the arrow, the Takip modu and Dron boxes and the top view together
af_scenario(scenario_bridge_stopped_screen bridge_stopped_screen.json bridge_stopped_screen.ini 221 --kip sim --boyut 1920x1080)
# a playback ends (its chain closed, or a live chain came): the number is on the arrow again
af_scenario(scenario_replay_exit_arrow replay_exit_arrow.json replay_exit_arrow.ini 223 --kip sim --boyut 1920x1080)

# The introduction tour for someone who opens the interface for the first time. Off screen it starts by itself only with
# --tanitim-turu, so no other scenario sees it. The first opening in the sim shows it and writes that it was seen; the
# next opening (that layout file) does not, Yardım and Kurulum → Ayarlar open it again; real flight never by itself,
# from Yardım without the sim's steps; nothing under it can be clicked, hovered or reached by a shortcut
af_scenario(scenario_tour_first tour_first.json tour_first.ini 230 --kip sim --boyut 1920x1080 --tanitim-turu)
set_tests_properties(scenario_tour_first PROPERTIES FIXTURES_SETUP tour_seen)
af_scenario_after(scenario_tour_again tour_first.ini tour_again.json tour_again.ini 231 --kip sim --boyut 1920x1080
	--tanitim-turu)
set_tests_properties(scenario_tour_again PROPERTIES FIXTURES_REQUIRED tour_seen)
af_scenario(scenario_tour_real tour_real.json tour_real.ini 232 --kip gercek --boyut 1920x1080 --tanitim-turu)
add_test(NAME make_tour_autopilot COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_px4_commander
	-DDST=${AF_WORK}/autopilot_tour -P ${CMAKE_CURRENT_SOURCE_DIR}/make_commander_autopilot.cmake)
set_tests_properties(make_tour_autopilot PROPERTIES FIXTURES_SETUP tour_autopilot)
af_scenario(scenario_tour_clicks tour_clicks.json tour_clicks.ini 233 --kip sim --boyut 1920x1080 --tanitim-turu
	--autopilot ${AF_WORK}/autopilot_tour)
set_tests_properties(scenario_tour_clicks PROPERTIES FIXTURES_REQUIRED tour_autopilot)
# every step: the highlight on its item, the box inside the window over nothing it tells about, no text cut; in the
# smallest window the layout fits, 1366 × 768's maximised window (drawn at 95 %), 1920 × 1080's maximised and whole one
set(AF_TOUR 234)
foreach(size 1370x724 1437x732 1854x1011 1920x1080)
	af_scenario(scenario_tour_steps_${size} tour_steps.json tour_steps_${size}.ini ${AF_TOUR} --kip sim --boyut ${size})
	math(EXPR AF_TOUR "${AF_TOUR} + 1")
endforeach()
# the same with a saved scale larger than the screen allows: 135 % on 1920 × 1080, 95 % on 1366 × 768 (as ui_scale_fits_*)
af_scenario_after(scenario_tour_scaled_135 olcek_175_kaynak.ini tour_scaled_135.json tour_scaled_135.ini 238 --kip sim
	--boyut 1920x1008)
set_property(TEST scenario_tour_scaled_135 APPEND PROPERTY ENVIRONMENT AUTO_FOLLOW_EKRAN=1920x1048)
af_scenario_after(scenario_tour_scaled_95 olcek_175_kaynak.ini tour_scaled_95.json tour_scaled_95.ini 239 --kip sim
	--boyut 1366x696)
set_property(TEST scenario_tour_scaled_95 APPEND PROPERTY ENVIRONMENT AUTO_FOLLOW_EKRAN=1366x736)
set_tests_properties(scenario_tour_scaled_135 scenario_tour_scaled_95 PROPERTIES FIXTURES_REQUIRED scale_layout_175)
# a picture of every step at 1600 × 900 (work/scenario_tour_pictures/tur_NN.png), the sample frame in the camera
af_scenario(scenario_tour_pictures tour_pictures.json tour_pictures.ini 240 --kip sim --boyut 1600x900
	--ornek-kare ${CMAKE_CURRENT_SOURCE_DIR}/samples/kamera/ornek_kare.jpg)

# The follow mode's AF_ settings on the Takip modu card, written with PX4's own client (px4-param set, then read
# back), refused out of PX4's limits (parameters.json), back to the default (param reset), asked first while AUTO FOLLOW
# flies; shut with no PX4 and in real flight; and "Kodu aç": the module's files, read only. A stand-in PX4 (a fake /proc
# tree, a stand-in px4-param and parameters.json, short stand-in code files) made anew at every run by
# samples/bin/sahte_px4_param_kur.py
foreach(case takip_ayar_yaz:285:sim takip_ayar_kapali:286:sim takip_ayar_gercek:287:gercek takip_kod:288:sim)
	string(REPLACE ":" ";" parts ${case})
	list(GET parts 0 name)
	list(GET parts 1 offset)
	list(GET parts 2 mode)
	set(extra)
	if(name STREQUAL "takip_ayar_kapali")
		set(extra --px4-yok)
	endif()
	set(AF_RUNNER python3 ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_px4_param_kur.py ${AF_WORK}/${name} ${extra} --)
	af_scenario(scenario_${name} ${name}.json ${name}.ini ${offset} --kip ${mode} --boyut 1920x1080
		--autopilot ${AF_WORK}/${name}/autopilot --proc-kok ${AF_WORK}/${name}/proc
		--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
endforeach()
unset(AF_RUNNER)
af_scenario(scenario_takip_kod_yok takip_kod_yok.json takip_kod_yok.ini 289 --kip sim --boyut 1920x1080
	--autopilot ${AF_WORK}/takip_kod_yok_autopilot
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
# every AF_ parameter of PX4 on the card by the catalogue's param_prefix (takip_modu.yaml), with or
# without PX4: the catalogue's names first in its order with its Turkish lines, then AF_ENABLE and a parameter the
# module gets (AF_YENI, only in the build) by name with its shortDesc; a name of the catalogue in neither PX4 nor the
# build is marked
foreach(case takip_ayar_onek:315: takip_ayar_onek_px4_yok:316:--px4-yok)
	string(REPLACE ":" ";" parts ${case})
	list(GET parts 0 name)
	list(GET parts 1 offset)
	list(LENGTH parts count)
	set(extra)
	if(count GREATER 2)
		list(GET parts 2 extra)
	endif()
	set(AF_RUNNER python3 ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_px4_param_kur.py ${AF_WORK}/${name} ${extra}
		--yeni-param --eksik-param --)
	af_scenario(scenario_${name} ${name}.json ${name}.ini ${offset} --kip sim --boyut 1920x1080
		--autopilot ${AF_WORK}/${name}/autopilot --proc-kok ${AF_WORK}/${name}/proc
		--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
endforeach()
unset(AF_RUNNER)

# The fields of the follow mode's auto_follow_status that the bridge puts
# in output.auto_follow.other (a new one) under the Takip modu card's DURUM, name = value, live, none when empty or
# without the bridge; a build whose parameters.json has no AF_ at all (without the module) is said so on the card
af_scenario(scenario_durum_diger durum_diger.json durum_diger.ini 330 --kip sim --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
set(AF_RUNNER python3 ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_px4_param_kur.py ${AF_WORK}/takip_ayar_af_yok --af-yok --)
af_scenario(scenario_takip_ayar_af_yok takip_ayar_af_yok.json takip_ayar_af_yok.ini 331 --kip sim --boyut 1920x1080
	--autopilot ${AF_WORK}/takip_ayar_af_yok/autopilot --proc-kok ${AF_WORK}/takip_ayar_af_yok/proc
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
unset(AF_RUNNER)

# the eight values of QGC's telemetry bar on the Sayılar card (QGC v5.1.4's computation, test_mavlink's
# qgc* cases): added at one click under their own heading, their sources named; "—" and why; 4 columns on a wide card,
# a scroll bar on a small window; "kayıtta yok" in a playback
af_scenario(scenario_qgc_degerleri qgc_degerleri.json qgc_degerleri.ini 360 --kip gercek --boyut 1920x1080)
af_scenario(scenario_qgc_degerleri_yok qgc_degerleri_yok.json qgc_degerleri_yok.ini 361 --kip sim --boyut 1366x768)
af_scenario(scenario_qgc_degerleri_kayit qgc_degerleri_kayit.json qgc_degerleri_kayit.ini 362 --kip sim --boyut 1920x1080)

# the GPS and the follow mode's state on Değerler (real flight, sim); the playback's are in scenario_qgc_degerleri_kayit
af_scenario(scenario_gps_follow_real gps_takip_gercek.json gps_follow_real.ini 520 --kip gercek --boyut 1920x1080)
af_scenario(scenario_gps_follow_sim gps_takip_sim.json gps_follow_sim.ini 521 --kip sim --boyut 1366x768)

# the on-screen sticks (Kumanda; samples/bin/sahte_surecler.py: PX4 comes and goes); none in real flight
set(AF_RUNNER python3 ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_surecler.py ${AF_WORK}/proc_kumanda
	${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_empty --)
af_scenario(scenario_sticks_sim kumanda_sim.json sticks_sim.ini 522 --kip sim --boyut 1366x768
	--proc-kok ${AF_WORK}/proc_kumanda)
unset(AF_RUNNER)
af_scenario(scenario_sticks_real kumanda_gercek.json sticks_real.ini 523 --kip gercek --boyut 1366x768)

# Durum: the recording's own warnings, two recorders, two chains
set(AF_RUNNER python3 ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_surecler.py ${AF_WORK}/proc_iki_program
	${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_empty --)
af_scenario(scenario_two_programs durum_iki_program.json two_programs.ini 524 --kip sim --boyut 1366x768
	--proc-kok ${AF_WORK}/proc_iki_program)
unset(AF_RUNNER)

# the person's speed in the Kayıtlar list, on a large and a small window (gates 340-341)
af_scenario(scenario_records_speed records_speed.json records_speed.ini 340 --kip sim --boyut 1920x1080)
af_scenario(scenario_records_speed_small records_speed.json records_speed_small.ini 341 --kip sim --boyut 1437x732)

# "Simi aç"'s opening made robust for the team. test_sim_launch: the setup check read for what the
# sim needs, kur.sh run by the interface, the reason of a sim terminal that closes at once. Scenarios 350-353: a fresh
# copy of samples/autopilot_kur whose name says what its stand-in kur.sh does (_yeniden: PX4 built again, kur.sh mends;
# _bozuk: kur.sh fails); a stand-in terminal that runs the command (samples/autopilot has no px4_sitl target: make
# stops at once); the boxes' frame size while the camera is not live.
af_unit_test(test_sim_launch)
foreach(mode IN ITEMS yeniden bozuk)
	add_test(NAME copy_autopilot_kur_${mode} COMMAND sh -c "mkdir -p \"$(dirname \"$1\")\" && rm -rf \"$1\" && cp -r \"$0\" \"$1\""
		${CMAKE_CURRENT_SOURCE_DIR}/samples/autopilot_kur ${AF_WORK}/autopilot_kur_${mode})
	set_tests_properties(copy_autopilot_kur_${mode} PROPERTIES FIXTURES_SETUP autopilot_kur_${mode})
endforeach()
af_scenario(scenario_sim_open_kur sim_open_kur.json sim_open_kur.ini 350 --kip sim --boyut 1920x1080
	--autopilot ${AF_WORK}/autopilot_kur_yeniden)
set_tests_properties(scenario_sim_open_kur PROPERTIES FIXTURES_REQUIRED autopilot_kur_yeniden)
af_scenario(scenario_sim_open_kur_fails sim_open_kur_fails.json sim_open_kur_fails.ini 351 --kip sim --boyut 1920x1080
	--autopilot ${AF_WORK}/autopilot_kur_bozuk)
set_tests_properties(scenario_sim_open_kur_fails PROPERTIES FIXTURES_REQUIRED autopilot_kur_bozuk)
set(AF_RUNNER env LC_ALL=C) # make's own words are checked: in Turkish it says "Durdu.", not "Stop."
af_scenario(scenario_sim_open_exits sim_open_exits.json sim_open_exits.ini 352 --kip sim --boyut 1920x1080
	--terminal ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_terminal)
unset(AF_RUNNER)
# an answer of the chain that comes after 15 s (a heavy block) is still taken
af_chain_scenario(scenario_chain_late_answer gec_cevap.json chain_late_answer.json chain_late_answer.ini 465 --kip sim
	--boyut 1920x1080)
# a late answer is written only to its own request's card: a file attached meanwhile waits for its own answer
af_chain_scenario(scenario_chain_late_answer_other_file gec_cevap_baska_dosya.json chain_late_answer_other_file.json
	chain_late_answer_other_file.ini 471 --kip sim --boyut 1920x1080)
# the interface opened a second time on the same status port: it says so and leaves, the first one loses nothing
af_unit_test(test_single_instance)
math(EXPR second_mav "24445 + 466")
math(EXPR second_vis "25610 + 466")
add_test(NAME second_opening COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/ikinci_acilis.py ${AF_WORK}/second_opening
	${CMAKE_CURRENT_SOURCE_DIR}/samples ${second_vis} -- $<TARGET_FILE:auto-follow-arayuz> --gz-yok --kip sim --boyut 1280x800
	--mavlink-port ${second_mav} --kopru-port 27079 --kopru-istek 127.0.0.1:28078 --ayar-adresi 127.0.0.1:29077
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_empty --autopilot ${CMAKE_CURRENT_SOURCE_DIR}/samples/autopilot
	--gunluk-klasoru ${AF_WORK}/second_opening/gunluk --kayit-klasoru ${AF_WORK}/second_opening/kayitlar
	--gazebo-kayitlari ${AF_WORK}/second_opening/gz_log --terminal true --zincir-komutu true)
set_tests_properties(second_opening PROPERTIES TIMEOUT 120 LABELS scenario
	ENVIRONMENT "QT_QPA_PLATFORM=offscreen;AUTO_FOLLOW_PORTAL_KAPALI=1;GZ_PARTITION=af_sinama;GZ_IP=127.0.0.1")
# ▶ stays shut while the terminal compiles PX4 and comes back when the terminal is closed or its command fails
af_scenario(scenario_sim_open_compiling sim_open_compiling.json sim_open_compiling.ini 464 --kip sim --boyut 1920x1080
	--terminal ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_terminal_derleyen)
# Ubuntu's gnome-terminal client ("gnome-terminal.real ... -- bash -i -c <line>") leaves by itself while the shell compiles:
# it is not taken for the shell, so ▶ stays shut and the compiling is not stopped
af_scenario(scenario_sim_open_terminal_client sim_open_terminal_client.json sim_open_terminal_client.ini 470 --kip sim
	--boyut 1920x1080 --terminal ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_terminal_istemcili)
af_scenario(scenario_frame_fallback frame_fallback.json frame_fallback.ini 353 --kip sim --boyut 1920x1080)

# QGC's attitude indicator (QGC's colours, Mission Planner's numbers: a pitch ladder and a roll scale)
# and its battery on the Sayılar card, added with "QGC'deki değerleri ekle"; its "Next WP distance" only in the list
# (PX4 v1.17 never sends it for a multicopter) (test_mavlink's qgcAttitude*, qgcNextWaypoint*, qgcBattery* cases);
# grey with "—" and why without data, "kayıtta yok" in a playback; the bar's names as on QGC's screen
af_scenario(scenario_yapay_ufuk yapay_ufuk.json yapay_ufuk.ini 370 --kip gercek --boyut 1920x1080)
af_scenario(scenario_yapay_ufuk_yok yapay_ufuk_yok.json yapay_ufuk_yok.ini 371 --kip sim --boyut 1366x768)
af_scenario(scenario_yapay_ufuk_kayit yapay_ufuk_kayit.json yapay_ufuk_kayit.ini 372 --kip sim --boyut 1920x1080)

# The arm status indicator: the drone's arm state in the top strip, always in sight and in both modes: Mission Planner's
# look and timing (DISARMED red, ARMED larger for 8 s), a grey "—" without PX4's heartbeat, after 3 s of silence or with
# two PX4 of one number; not tied to the attitude indicator
af_scenario(scenario_arm_state arm_state.json arm_state.ini 395 --kip sim --boyut 1366x768)
af_scenario(scenario_arm_state_real arm_state_real.json arm_state_real.ini 396 --kip gercek --boyut 1920x1080)

# The 3D attitude view ("Yönelim (3B)" on the Sayılar card): PX4's ATTITUDE as it comes, a chase camera, the front arms
# red, a compass ring; a new picture only for a new attitude; it scales with the card. Its own; the 2D attitude
# indicator stays as it is
af_unit_test(test_attitude_view)
af_scenario(scenario_attitude_3d attitude_3d.json attitude_3d.ini 398 --kip sim --boyut 1920x1080)
af_scenario(scenario_attitude_3d_real attitude_3d_real.json attitude_3d_real.ini 399 --kip gercek --boyut 1366x768)

# The attitude indicator and the 3D attitude view open on every start, in both modes: the one missing from
# the saved choice comes at the top of the Sayılar card (the attitude indicator first); one already in it keeps its place
# and is not added twice; closed with ✎ Düzenle it stays closed in that run (views and modes changed) and comes back at
# the next start. 1 → 2 → 3 go on from each other's layout file; "old" starts from a layout an earlier version saved
af_scenario(scenario_numbers_start_1 numbers_start_1.json numbers_start.ini 400 --kip sim --boyut 1920x1080)
set_tests_properties(scenario_numbers_start_1 PROPERTIES FIXTURES_SETUP numbers_start)
af_scenario_after(scenario_numbers_start_2 numbers_start.ini numbers_start_2.json numbers_start_2.ini 401 --boyut 1920x1080)
set_tests_properties(scenario_numbers_start_2 PROPERTIES FIXTURES_REQUIRED numbers_start FIXTURES_SETUP numbers_start_2)
af_scenario_after(scenario_numbers_start_3 numbers_start_2.ini numbers_start_3.json numbers_start_3.ini 402 --boyut 1920x1080)
set_tests_properties(scenario_numbers_start_3 PROPERTIES FIXTURES_REQUIRED numbers_start_2)
af_scenario_from_sample(scenario_numbers_start_old onceki_surum.ini numbers_start_old.json numbers_start_old.ini 403
	--kip gercek --boyut 1366x768)

# Camera panel and title fixes. The name once: in the window's title, not again in the top strip under it (QGC's
# top bar has no application name either). The camera title in frame matching: while the shown frames (the chain's)
# come visibly slower than the camera's, both rates are said; while the chain keeps up the title is as before (the
# camera is never live off screen: the title is checked with values). A box the picture's edge cuts has that edge open,
# its own edges drawn: the chain's boxes (cut to the picture by the chain: they end at 0 / the width / the height), the
# purple box (reaching beyond the picture) on the full-size trial, and A | B's boxes on the sample frame
af_scenario(scenario_app_name_once app_name_once.json app_name_once.ini 412 --kip sim --boyut 1366x768)
af_scenario(scenario_camera_shown_rate camera_shown_rate.json camera_shown_rate.ini 413 --kip sim --boyut 1920x1080)
af_scenario(scenario_camera_box_edges camera_box_edges.json camera_box_edges.ini 410 --kip sim --boyut 1920x1080
	--kayit-klasoru ${AF_TRUTH_BOX}/kayitlar)
set_tests_properties(scenario_camera_box_edges PROPERTIES FIXTURES_REQUIRED truth_box_video)
af_scenario(scenario_camera_box_edges_ab camera_box_edges_ab.json camera_box_edges_ab.ini 411 --kip sim --boyut 1920x1080
	--ornek-kare ${CMAKE_CURRENT_SOURCE_DIR}/samples/kamera/ornek_kare.jpg)
# the purple box (a Canvas as large as the panel) is painted again only when its box or its cut edges change, not with
# every status packet while the person stands
af_scenario(scenario_camera_truth_box_repaint camera_truth_box_repaint.json camera_truth_box_repaint.ini 414 --kip sim
	--boyut 1920x1080 --kayit-klasoru ${AF_TRUTH_BOX}/kayitlar)
set_tests_properties(scenario_camera_truth_box_repaint PROPERTIES FIXTURES_REQUIRED truth_box_video)

# The easy shutdown, in the sim mode only. Stopping is what is tested, so these runs use real stand-in
# processes (samples/bin/kapatma: named as PX4, Gazebo, the chain, sim_kayit and the helpers are, so that the process
# finder finds them by their command lines) and the real /proc, each run in a Gazebo partition of its own: the interface
# can signal only that run's stand-ins. kosucu.py starts the interface and the stand-ins, obeys the scenario's printed
# orders (SAHTE_AC, SAHTE_KAPAT, SINYAL) and, after the interface left, checks what still runs, in which order things were
# stopped and what the interface printed; then it stops whatever of the run is left.
# af_stop_scenario(<test name> <scenario file> <port offset> [runner options...] [-- interface arguments...])
set(AF_STOP_BIN ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/kapatma)
function(af_stop_scenario name file offset)
	set(runner_options)
	set(app_options)
	set(in_app OFF)
	foreach(a IN LISTS ARGN)
		if(a STREQUAL "--")
			set(in_app ON)
		elseif(in_app)
			list(APPEND app_options "${a}")
		else()
			list(APPEND runner_options "${a}")
		endif()
	endforeach()
	set(AF_RUNNER python3 ${AF_STOP_BIN}/kosucu.py --is ${AF_WORK}/${name} ${runner_options} --)
	af_scenario(${name} ${file} ${name}.ini ${offset} --boyut 1920x1080 --proc-kok /proc
		--terminal ${AF_STOP_BIN}/sahte_terminal --zincir-komutu ${AF_STOP_BIN}/vision_zinciri
		--kayit-komutu ${AF_STOP_BIN}/sim_kayit --kopru-komutu ${AF_STOP_BIN}/sim_px4_kopru
		--kutu-komutu ${AF_STOP_BIN}/sim_kutu_paylas --konum-komutu ${AF_STOP_BIN}/sim_konum_paylas ${app_options})
	set_tests_properties(${name} PROPERTIES TIMEOUT 120 ENVIRONMENT
		"QT_QPA_PLATFORM=offscreen;AUTO_FOLLOW_PORTAL_KAPALI=1;GZ_IP=127.0.0.1;PYTHONDONTWRITEBYTECODE=1")
endfunction()
set(AF_ALL_SIX --ac kayit:deneme --ac zincir:v01_onnx --ac px4 --ac gz --ac kutu --ac konum --ac kopru --gecikme kayit=1.5)
set(AF_STOPPED_LINE "arayüz kapanıyor: arkada çalışanlar durduruldu")
# Simi kapat: the confirmation lists what stops; recording (waited for) → chain → PX4 → Gazebo and the helpers
af_stop_scenario(scenario_stop_sim_close stop_sim_close.json 250 ${AF_ALL_SIX} --sira kayit,zincir,px4,gz+kutu+konum+kopru
	-- --kip sim)
# Simi kapat leaves a chain that plays a recorded trial (it needs no sim)
af_stop_scenario(scenario_stop_sim_close_replay stop_sim_close_replay.json 251
	--ac zincir:${CMAKE_CURRENT_SOURCE_DIR}/samples/kayitlar --ac px4 --ac gz --kalmali zincir --sinyalsiz zincir -- --kip sim)
# ... also beside one fed by the sim: that one alone stops. The playback was started from a terminal, its trial given
# relative to that terminal's folder, behind an option with a value
af_stop_scenario(scenario_stop_sim_close_two_chains stop_sim_close_two_chains.json 503
	--ac zincir:v01_onnx --ac oynatma --ac px4 --ac gz --kalmali oynatma --sinyalsiz oynatma --sira zincir,px4,gz -- --kip sim)
# the chain's start is watched: a chain that cannot open says why (its log's error line), a second start is refused while
# the first one opens, and neither a slow opening nor the user's own Durdur is called a failure
af_scenario(scenario_chain_start_fails chain_start_fails.json chain_start_fails.ini 460 --kip sim --boyut 1920x1080
	--zincir-komutu ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_zincir_acilamaz)
af_stop_scenario(scenario_chain_start_once chain_start_once.json 461 -- --kip sim)
# the chain's own record that cannot be written any more: one line in Olaylar, from its status
af_scenario(scenario_chain_record_stops chain_record_stops.json chain_record_stops.ini 463 --kip sim --boyut 1920x1080)
# the sim the interface opened closes by itself (PX4's window closed): the chain fed by it gets Ctrl+C with the helpers.
# The chain starts after the opening's scan (SAHTE_AC), as one started from the window: else the opening asks about it
af_stop_scenario(scenario_stop_sim_gone stop_sim_gone.json 252 --sira px4,zincir+kutu+konum+kopru+gz
	-- --kip sim)
# closing the window while something runs: the question; Vazgeç (Esc) keeps it open; Açık bırak ve kapat (Ctrl+Q) as before
af_stop_scenario(scenario_stop_app_cancel_leave stop_app_cancel_leave.json 253 --ac px4 --ac gz --ac zincir:v01_onnx
	--kalmali hepsi --sinyalsiz px4,gz,zincir --satir "arayüz kapanıyor: arkada çalışanlar açık bırakıldı" -- --kip sim)
# Hepsini durdur ve kapat (Enter, the default): in order, every step in the window, then the interface closes
af_stop_scenario(scenario_stop_app_all stop_app_all.json 254 ${AF_ALL_SIX} --sira kayit,zincir,px4,gz+kutu+konum+kopru
	--satir ${AF_STOPPED_LINE} -- --kip sim)
# nothing runs: the window closes without a question and saves its layout, as before
af_stop_scenario(scenario_stop_app_nothing stop_app_nothing.json 255
	--dosyada ${AF_WORK}/scenario_stop_app_nothing.ini::main= --yok-satir "arayüz kapanıyor" -- --kip sim)
# a closed terminal (SIGHUP; two of them, as bash passes one on and the kernel sends one more when bash leaves) and kill
# (SIGTERM): Hepsini durdur ve kapat without a question; a second signal a moment later (not SIGHUP): out at once
set(AF_SIGNAL_PORT 256)
foreach(sig hup term)
	af_stop_scenario(scenario_stop_signal_${sig} stop_signal_${sig}.json ${AF_SIGNAL_PORT} --ac kayit:deneme
		--ac zincir:v01_onnx --ac px4 --ac gz --ac kutu --gecikme kayit=1.5 --sira kayit,zincir,px4,gz+kutu --satir ${AF_STOPPED_LINE} --en-erken-sinyal 40
		-- --kip sim)
	math(EXPR AF_SIGNAL_PORT "${AF_SIGNAL_PORT} + 1")
endforeach()
af_stop_scenario(scenario_stop_signal_twice stop_signal_twice.json 258 --ac kayit:deneme --ac px4 --ac gz --gecikme kayit=8
	--kalmali kayit,px4,gz --sinyalsiz px4,gz --olay "kayit SIGINT" --cikis 143 --en-erken-sinyal 1.5 -- --kip sim)
# what does not stop on Ctrl+C: SIGTERM after its time (the chain 5 s; Gazebo by the orphan watch's rule, 5 s + 5 s)
af_stop_scenario(scenario_stop_stubborn stop_stubborn.json 259 --ac zincir:v01_onnx --ac px4 --ac gz --inatci zincir,gz
	--sira zincir,px4,gz --olay "zincir SIGTERM" --olay "gz SIGTERM" --satir ${AF_STOPPED_LINE} -- --kip sim)
# the opening, PX4 missing while the chain, a helper and sim_kayit run (left from an earlier session): asked once
af_stop_scenario(scenario_stop_leftovers_stop stop_leftovers_stop.json 260 --ac zincir:v01_onnx --ac kutu --ac kayit:deneme
	--sira kayit,zincir,kutu -- --kip sim)
af_stop_scenario(scenario_stop_leftovers_tour_leave stop_leftovers_tour_leave.json 261 --ac zincir:v01_onnx --kalmali hepsi
	--sinyalsiz zincir -- --kip sim --tanitim-turu)
# opened again for its scale while the sim starts: its own helpers are no leftovers
af_stop_scenario(scenario_stop_leftovers_reopened stop_leftovers_reopened.json 504 --ac zincir:v01_onnx --ac kutu
	--kalmali hepsi --sinyalsiz zincir,kutu -- --kip sim)
set_property(TEST scenario_stop_leftovers_reopened APPEND PROPERTY ENVIRONMENT AUTO_FOLLOW_YENIDEN_ACILDI=1)
# PX4 runs: not asked (as before)
af_stop_scenario(scenario_stop_leftovers_px4 stop_leftovers_px4.json 262 --ac px4 --ac gz --ac zincir:v01_onnx
	--kalmali hepsi --sinyalsiz px4,gz,zincir -- --kip sim)
# real flight: nothing changes (no question at the opening or the close, a signal stops nothing)
af_stop_scenario(scenario_stop_real_mode stop_real_mode.json 263 --ac px4 --ac gz --ac zincir:v01_onnx --kalmali hepsi
	--sinyalsiz px4,gz,zincir --yok-satir "arayüz kapanıyor" -- --kip gercek)
af_stop_scenario(scenario_stop_real_signal stop_real_signal.json 264 --ac px4 --ac gz --ac zincir:v01_onnx --kalmali hepsi
	--sinyalsiz px4,gz,zincir --en-erken-sinyal 3 -- --kip gercek)
# Ctrl+C in the terminal (SIGINT): everything of the interface's partition stopped in order; never what is not its
# own: a PX4 and a chain of another Gazebo partition, QGC (whatever its partition) and a direction sender started
# from a terminal
af_stop_scenario(scenario_stop_signal_int stop_signal_int.json 265 --ac kayit:deneme --ac zincir:v01_onnx --ac px4 --ac gz
	--ac kutu --ac px4@baska --ac zincir:v01_onnx@baska --ac qgc --ac yon --sira kayit,zincir,px4,gz+kutu
	--kalmali px4_baska,zincir_baska,qgc,yon --sinyalsiz px4_baska,zincir_baska,qgc,yon --satir ${AF_STOPPED_LINE}
	--en-erken-sinyal 40 -- --kip sim)
# PX4 and a helper that do not stop on Ctrl+C: PX4 gets SIGTERM after 10 s, the helper after 5 s
af_stop_scenario(scenario_stop_stubborn_px4 stop_stubborn_px4.json 266 --ac px4 --ac gz --ac kutu --inatci px4,kutu
	--sira px4,gz+kutu --olay "px4 SIGTERM" --olay "kutu SIGTERM" --satir ${AF_STOPPED_LINE} -- --kip sim)
# the opening's question is open when PX4 comes (a sim started from a terminal): the list empties, the question closes
# by itself and nothing is stopped
af_stop_scenario(scenario_stop_leftovers_px4_came stop_leftovers_px4_came.json 267 --ac zincir:v01_onnx --ac kutu
	--kalmali px4,zincir,kutu --sinyalsiz zincir,kutu -- --kip sim)
# the same question while what was left ends by itself, without any PX4
af_stop_scenario(scenario_stop_leftovers_ended stop_leftovers_ended.json 467 --ac zincir:v01_onnx -- --kip sim)

# the review of the whole interface: what is written is whole, at the smallest window and a full screen
foreach(size 1370x724 1920x1080)
	math(EXPR AF_REVIEW "${AF_REVIEW}+1")
	math(EXPR offset "490 + ${AF_REVIEW}")
	af_scenario(scenario_review_texts_${size} review_texts.json review_texts_${size}.ini ${offset} --kip sim --boyut ${size}
		--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
endforeach()

# m20 "yenileme yükü": the boxes, the arrows and the SİM row are made only while the view Bloklar is on the screen
af_scenario(scenario_refresh_load refresh_load.json refresh_load.ini 495 --kip sim --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)

# m06 "ekran kartı": which graphics card draws the sim, asked of a stand-in for the Autopilot's ekran_karti.py
af_unit_test(test_graphics_card)
af_scenario(scenario_graphics_card graphics_card.json graphics_card.ini 496 --kip sim --boyut 1920x1080
	--autopilot ${CMAKE_CURRENT_SOURCE_DIR}/samples/ekran_karti)

# m20 "kalan seçenekler": the model's person class, the comparison without video, the summary again, the record's video
af_chain_scenario(scenario_model_class model_sinifi.json model_class.json model_class.ini 497 --kip sim --boyut 1920x1080
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
af_scenario(scenario_record_options record_options.json record_options.ini 498 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_sim --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)

# the detector is the sim's true box: Durum warns when the program that sends it does not run
af_scenario(scenario_truth_box_gone truth_box_gone.json truth_box_gone.ini 499 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_sim)
af_scenario(scenario_truth_box_there truth_box_there.json truth_box_there.ini 500 --kip sim --boyut 1920x1080
	--proc-kok ${CMAKE_CURRENT_SOURCE_DIR}/samples/proc_yardimci)

# a trial played with another preset: from the Preset menu while it plays (the same trial, the same frame), from Kayıtlar
af_chain_scenario(scenario_replay_other_preset oynatma_preset.json replay_other_preset.json replay_other_preset.ini 501
	--kip sim --boyut 1920x1080 --proc-kok @CALISMA@/proc --zincir-komutu ${CMAKE_CURRENT_SOURCE_DIR}/samples/bin/sahte_zincir_yasayan
	--katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/vision --katalog ${CMAKE_CURRENT_SOURCE_DIR}/samples/catalog/autopilot)
# Kurulum: the two repositories' commits and tez-* tags
af_unit_test(test_repo_versions)
target_compile_definitions(test_repo_versions PRIVATE AF_TESTS="${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME make_tag_repos COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/make_tag_repos.sh
	${CMAKE_CURRENT_SOURCE_DIR}/samples/autopilot ${AF_WORK}/surumler farkli)
set_tests_properties(make_tag_repos PROPERTIES FIXTURES_SETUP tag_repos TIMEOUT 60)
af_scenario(scenario_repo_versions repo_versions.json repo_versions.ini 502 --kip sim --boyut 1370x724
	--autopilot ${AF_WORK}/surumler/autopilot --vision-klasoru ${AF_WORK}/surumler/vision)
set_tests_properties(scenario_repo_versions PROPERTIES FIXTURES_REQUIRED tag_repos)

# Every scenario reads the records folder made at test time (af_scenario's --kayit-klasoru): its fixture is appended here,
# after the scenarios' own set_tests_properties(... FIXTURES_REQUIRED ...), which replace the list. Keep this last.
get_property(af_scenarios GLOBAL PROPERTY AF_SCENARIO_TESTS)
set_property(TEST ${af_scenarios} APPEND PROPERTY FIXTURES_REQUIRED sample_records)
