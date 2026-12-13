# Set compile diagnostics on one project target and link the runtime into its final binary.
function(apply_project_diagnostics target kind)
    target_compile_options("${target}" PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic>")
    if(PRETAHOVANA_SANITIZER STREQUAL "")
        return()
    endif()

    set(flag "-fsanitize=${PRETAHOVANA_SANITIZER}")
    target_compile_options("${target}" PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${flag};-fno-omit-frame-pointer>")
    if(PRETAHOVANA_SANITIZER STREQUAL "address,undefined")
        # Make a UBSan finding fail its test even when the runtime could continue.
        target_compile_options("${target}" PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-fno-sanitize-recover=undefined>")
    endif()
    if(kind MATCHES "^(EXECUTABLE|SHARED_LIBRARY)$")
        target_link_options("${target}" PRIVATE "${flag}")
    endif()
endfunction()
