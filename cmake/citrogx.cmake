# RE_3DS: CitroGX with a picture for each eye (tools/3ds/citrogx-stereo.patch), put into the submodule's files once.
set(citrogx ${CMAKE_CURRENT_SOURCE_DIR}/third_party/citrogx)
set(patch ${CMAKE_CURRENT_SOURCE_DIR}/tools/3ds/citrogx-stereo.patch)
find_package(Git REQUIRED)
execute_process(COMMAND ${GIT_EXECUTABLE} apply --reverse --check ${patch} WORKING_DIRECTORY ${citrogx}
                RESULT_VARIABLE missing OUTPUT_QUIET ERROR_QUIET)
if(missing)
    execute_process(COMMAND ${GIT_EXECUTABLE} apply ${patch} WORKING_DIRECTORY ${citrogx} RESULT_VARIABLE failed)
    if(failed)
        message(FATAL_ERROR "cannot apply ${patch}: is third_party/citrogx checked out as committed?")
    endif()
endif()
