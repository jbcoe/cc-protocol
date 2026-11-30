# The root CMakeLists.txt fetches proxy.
add_library(proxy INTERFACE)
target_include_directories(proxy SYSTEM
                           INTERFACE "${proxy_SOURCE_DIR}/include")

xyz_add_test(
    NAME
    protocol_cases_test
    LINK_LIBRARIES
    xyz_protocol::protocol
    FILES
    cases_test.cc
    protocol_cases.cc
    shapes.cc)

xyz_add_test(
    NAME
    proxy_cases_test
    LINK_LIBRARIES
    proxy
    FILES
    cases_test.cc
    proxy_cases.cc
    shapes.cc)
target_compile_definitions(proxy_cases_test
                           PRIVATE XYZ_PROTOCOL_COMPARISON_USES_PROXY)

# The listing that README.md describes. The flags follow those of the build
# type on the command line, so every build type gives the same listing.
# Coverage counters would be part of the code, and an object compiled for
# link-time optimisation has no code to disassemble. x86-64-v3 is the level
# with AVX2, which the GCC of GitHub's runners targets by default. Nothing runs
# these objects, so the tests do not need it. The second list turns off the
# hardening that a distribution's GCC enables by default, so that it generates
# the code that a GCC built from source does.
find_package(Python3 COMPONENTS Interpreter)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU"
   AND CMAKE_SYSTEM_NAME STREQUAL "Linux"
   AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64"
   AND NOT ENABLE_COVERAGE
   AND Python3_FOUND
   AND CMAKE_OBJDUMP
   AND CMAKE_NM)
  set(machine_code_flags -O2 -DNDEBUG -march=x86-64-v3)
  set(machine_code_no_hardening_flags
      -fno-pie
      -fcf-protection=none
      -fno-stack-protector
      -fno-stack-clash-protection
      -fzero-init-padding-bits=standard
      -U_FORTIFY_SOURCE)

  add_library(protocol_cases_optimised OBJECT protocol_cases.cc)
  target_link_libraries(protocol_cases_optimised PRIVATE xyz_protocol::protocol)
  target_compile_options(
      protocol_cases_optimised PRIVATE ${machine_code_flags}
                                       ${machine_code_no_hardening_flags})

  add_library(proxy_cases_optimised OBJECT proxy_cases.cc)
  target_link_libraries(proxy_cases_optimised PRIVATE proxy)
  target_compile_options(
      proxy_cases_optimised PRIVATE ${machine_code_flags}
                                    ${machine_code_no_hardening_flags})
  set_target_properties(
      protocol_cases_optimised proxy_cases_optimised
      PROPERTIES INTERPROCEDURAL_OPTIMIZATION OFF)

  set(machine_code_listing "${CMAKE_CURRENT_BINARY_DIR}/machine_code.md")
  set(machine_code_listing_script
      "${PROJECT_SOURCE_DIR}/scripts/machine_code_listing.py")
  string(JOIN " " machine_code_compiler "GCC" "${CMAKE_CXX_COMPILER_VERSION}"
              "with" ${machine_code_flags})
  add_custom_command(
      OUTPUT "${machine_code_listing}"
      COMMAND
          Python3::Interpreter "${machine_code_listing_script}"
          --protocol-object "$<TARGET_OBJECTS:protocol_cases_optimised>"
          --proxy-object "$<TARGET_OBJECTS:proxy_cases_optimised>"
          --objdump "${CMAKE_OBJDUMP}" --nm "${CMAKE_NM}"
          --compiler "${machine_code_compiler}"
          --output "${machine_code_listing}"
      DEPENDS "${machine_code_listing_script}"
              "$<TARGET_OBJECTS:protocol_cases_optimised>"
              "$<TARGET_OBJECTS:proxy_cases_optimised>"
      COMMENT "Writing ${machine_code_listing}"
      VERBATIM)
  add_custom_target(machine_code_listing ALL DEPENDS "${machine_code_listing}")
endif()
