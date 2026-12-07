# Build the pinned submodule with our connection-lifetime fixes. Keep the
# checkout untouched and preserve compiler inputs on an unchanged reconfigure.
function(add_patched_ev)
    find_program(EV_PATCH_TOOL patch REQUIRED)
    set(upstream "${PROJECT_SOURCE_DIR}/ev")
    set(work "${PROJECT_BINARY_DIR}/_deps/ev-patch")
    set(source "${PROJECT_BINARY_DIR}/_deps/ev-src")
    set(patch_file "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ev-connection-cleanup.patch")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${patch_file}")

    file(GLOB_RECURSE inputs CONFIGURE_DEPENDS RELATIVE "${upstream}"
        "${upstream}/*.cc" "${upstream}/*.h" "${upstream}/*CMakeLists.txt")
    foreach(input IN LISTS inputs)
        configure_file("${upstream}/${input}" "${work}/${input}" COPYONLY)
    endforeach()
    execute_process(COMMAND "${EV_PATCH_TOOL}" -p1 --batch --forward --fuzz=0 -i "${patch_file}"
        WORKING_DIRECTORY "${work}" COMMAND_ERROR_IS_FATAL ANY)
    foreach(input IN LISTS inputs)
        configure_file("${work}/${input}" "${source}/${input}" COPYONLY)
    endforeach()

    add_subdirectory("${source}" "${PROJECT_BINARY_DIR}/_deps/ev-build" EXCLUDE_FROM_ALL)
    target_include_directories(net INTERFACE "${source}/ev")
    target_include_directories(reactor INTERFACE "${source}/ev")
endfunction()
