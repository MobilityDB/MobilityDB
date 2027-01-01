# The correctly rounded sin, cos, sinpi, cospi and atan2 of CORE-MATH, see
# CORE_MATH_REVISION. They are an object library that is part of libmeos.

include(CheckCSourceCompiles)
include(CheckSymbolExists)

add_library(coremath OBJECT
  src/binary64/sin/sin.c
  src/binary64/cos/cos.c
  src/binary64/sinpi/sinpi.c
  src/binary64/cospi/cospi.c
  src/binary64/atan2/atan2.c
  )
# Their names stay out of the dynamic symbol table of the library
set_target_properties(coremath PROPERTIES
  C_VISIBILITY_PRESET hidden
  POSITION_INDEPENDENT_CODE ON)

# sin and cos round with __builtin_roundeven, which GCC compiles to a call to
# the C23 function roundeven where the processor has no instruction for it.
# The C library of Windows lacks that function, so MEOS supplies it.
set(CMAKE_REQUIRED_LIBRARIES m)
check_c_source_compiles("
#include <math.h>
int main(void) { volatile double x = 2.5; return (int) __builtin_roundeven(x) - 2; }"
  MEOS_HAS_ROUNDEVEN)
unset(CMAKE_REQUIRED_LIBRARIES)
if(NOT MEOS_HAS_ROUNDEVEN)
  message(STATUS "Supplying roundeven, which the C library lacks, to core-math/")
  target_sources(coremath PRIVATE
    ${CMAKE_SOURCE_DIR}/meos/src/temporal/meos_roundeven.c)
endif()

# The sources raise and test floating-point exceptions. <fenv.h> defines the
# macro of an exception only where the target has it, and WebAssembly has none.
# The value 0 is the empty set of exceptions, which the functions of <fenv.h>
# raise and report as none.
foreach(_fe FE_INVALID FE_INEXACT FE_OVERFLOW FE_UNDERFLOW)
  check_symbol_exists(${_fe} "fenv.h" MEOS_HAS_${_fe})
  if(NOT MEOS_HAS_${_fe})
    message(STATUS "Defining ${_fe}, which <fenv.h> lacks, as no exception for core-math/")
    target_compile_definitions(coremath PRIVATE ${_fe}=0)
  endif()
endforeach()
# For the same reason clang ignores the FENV_ACCESS pragma of the sources, with
# a warning, when it compiles for WebAssembly
if(EMSCRIPTEN)
  target_compile_options(coremath PRIVATE "-Wno-ignored-pragmas")
endif()
