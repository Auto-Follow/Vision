# Task group 12 (r6 N8): a stand-in Autopilot folder whose only file is the stand-in px4-commander, made at test time.
#   cmake -DSRC=<samples/bin/sahte_px4_commander> -DDST=<folder> -P make_commander_autopilot.cmake
file(REMOVE_RECURSE "${DST}")
file(MAKE_DIRECTORY "${DST}/build/px4_sitl_default/bin")
file(COPY_FILE "${SRC}" "${DST}/build/px4_sitl_default/bin/px4-commander")
file(CHMOD "${DST}/build/px4_sitl_default/bin/px4-commander" PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
