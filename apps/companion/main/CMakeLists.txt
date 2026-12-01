idf_component_register(SRCS "demo.c" "home.c" "console.c" "descriptor.c" "stage.c" "stories.c" "story_agents.c" "story_mysql.c" "story_tenants.c" "story_files.c" INCLUDE_DIRS "." WHOLE_ARCHIVE REQUIRES sdgoods_board sdgoods_launcher sugarat_audio lvgl app_update esp_rom nvs_flash)
idf_build_get_property(python PYTHON)
set(packer "${CMAKE_CURRENT_LIST_DIR}/../assets/bundle.py")
set(bundle "${CMAKE_CURRENT_BINARY_DIR}/show.z")
set(bundle_inputs "${CMAKE_CURRENT_LIST_DIR}/portrait.rgb" "${CMAKE_CURRENT_LIST_DIR}/outfit.rgb"
    "${CMAKE_CURRENT_LIST_DIR}/logo.rgba" "${CMAKE_CURRENT_LIST_DIR}/hands.a8")
add_custom_command(OUTPUT "${bundle}" COMMAND "${python}" "${packer}" "${bundle}" ${bundle_inputs}
                   DEPENDS "${packer}" ${bundle_inputs} VERBATIM)
target_add_binary_data(${COMPONENT_LIB} "${bundle}" BINARY)
# The home animation redraws every frame: optimise it for speed (the app is built for size).
set_source_files_properties(home.c PROPERTIES COMPILE_OPTIONS "-O2")
target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/diagram.rgb" BINARY)
# Narration per story (IMA ADPCM, assets/speech.py). Stored as-is: ADPCM does not deflate.
foreach(story agents mysql tenants files)
    target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/speech_${story}.adpcm" BINARY)
endforeach()
target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/mini.rgb" BINARY)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-u tia_descriptor")
target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/portrait_eyes.rgb" BINARY)
target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/talk.rgb" BINARY)
target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/outfit_eyes.rgb" BINARY)
