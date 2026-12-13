execute_process(COMMAND bash "${SOURCE}/scripts/clean-revision.sh" "${SOURCE}"
    OUTPUT_VARIABLE revision OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE status)
if(NOT status EQUAL 0)
    set(revision "")
endif()
configure_file("${SOURCE}/cmake/build_revision.hpp.in" "${OUTPUT}" @ONLY)
