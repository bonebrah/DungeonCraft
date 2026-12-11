# SPDX-License-Identifier: GPL-2.0-or-later
string(RANDOM LENGTH 12 ALPHABET abcdef0123456789 unique)
set(work "${CMAKE_CURRENT_BINARY_DIR}/diagnostic-${unique}")
file(MAKE_DIRECTORY "${work}")
# GetTempPathW consults the child environment. Existing user logs are never selected.
foreach(mode IN ITEMS current unhandled)
  execute_process(COMMAND "${CMAKE_COMMAND}" -E env "TEMP=${work}" "TMP=${work}" "${PROBE}" "${mode}"
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 20)
  file(GLOB reports "${work}/DungeonCraftProbe-crash-*.log")
  if(mode STREQUAL "current")
    if(NOT status STREQUAL "0" OR reports OR NOT output MATCHES "Current thread stack:" OR
       NOT output MATCHES "dc-crash-probe.exe\\+0x[0-9a-f]+")
      message(FATAL_ERROR "Current trace failed (${status}): ${output} ${errors}")
    endif()
  else()
    list(LENGTH reports count)
    if(NOT status STREQUAL "83" OR NOT count EQUAL 1)
      message(FATAL_ERROR "Unhandled child result ${status}, reports ${reports}: ${errors}")
    endif()
    file(READ "${reports}" report)
    foreach(field IN ITEMS "exception 0xe0444301 flags=0x00000001" "PID=[0-9]+ TID=[0-9]+"
        "Fault: [^\n]+\\+0x[0-9a-f]+" "Parameter 0=0x3412" "Parameter 1=0xcafe"
        "Context PC=0x[0-9a-f]+ SP=0x[0-9a-f]+" "Frame [0-9]+: [^\n]*dc-crash-probe.exe\\+0x[0-9a-f]+")
      if(NOT report MATCHES "${field}")
        message(FATAL_ERROR "Missing ${field} in ${reports}:\n${report}")
      endif()
    endforeach()
  endif()
endforeach()
# Only the directory created by this invocation can reach this point.
file(REMOVE "${reports}")
file(REMOVE_RECURSE "${work}")
message(STATUS "Normal trace, fault location and caller, exception details and previous filter verified")
