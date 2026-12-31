# Links a module written in Blood into its Logos plugin: call it after logos_module().
# The archive is lib/lib<NAME>.a, from `blood build --emit staticlib`.
function(logos_blood_link NAME)
    set(target ${NAME}_module_plugin)
    target_sources(${target} PRIVATE ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/logos_blood_shim.cpp)
    set_source_files_properties(${CMAKE_CURRENT_FUNCTION_LIST_DIR}/logos_blood_shim.cpp
        PROPERTIES COMPILE_DEFINITIONS "LOGOS_BLOOD_MODULE_NAME=\"${NAME}\"")
    target_link_libraries(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lib/lib${NAME}.a)

    # A plugin with a missing symbol links on Linux and then fails to load, so refuse it here.
    # The protocol comes again after the archive for linkers that read the line once.
    if(TARGET logos-protocol::logos_protocol)
        target_link_libraries(${target} PRIVATE logos-protocol::logos_protocol)
    endif()
    if(APPLE)
        target_link_libraries(${target} PRIVATE pthread)
    else()
        target_link_libraries(${target} PRIVATE pthread dl m)
        target_link_options(${target} PRIVATE LINKER:--no-undefined)
    endif()
endfunction()
