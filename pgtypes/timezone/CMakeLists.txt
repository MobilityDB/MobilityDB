set(TZ_SOURCES
  ${CMAKE_CURRENT_SOURCE_DIR}/findtimezone.c
  ${CMAKE_CURRENT_SOURCE_DIR}/localtime.c
  ${CMAKE_CURRENT_SOURCE_DIR}/strftime.c
  )

# session_timezone and the functions of pgtz.c are those of the server in
# MobilityDB, see pgtypes/CMakeLists.txt. The other files have functions the
# server lacks.
if(MEOS)
  list(APPEND TZ_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/pgtz.c)
endif()
# The time zone database compiled into standalone MEOS
if(MEOS AND NOT MEOS_TZDATA_DIR)
  list(APPEND TZ_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tzdata_embedded.c)
endif()
# The time zone abbreviations of standalone MEOS
if(MEOS)
  list(APPEND TZ_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tznames_default.c)
endif()

set(PGTYPES_SOURCES ${PGTYPES_SOURCES} ${TZ_SOURCES}
  # Mandatory so that the variable update is visible in the parent directory's scope
  PARENT_SCOPE
  )
