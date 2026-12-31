# Keep the diagnostic independent of the desktop configuration and the
# camera's standalone tjpgd object. Only the no-OS port is compiled.
set(root "${PROJECT_SOURCE_DIR}/platforms/tab5/dependencies/lvgl")
set(src "${root}/src")
set(sources probe.c
    ${src}/lv_init.c
    ${src}/osal/lv_os.c ${src}/osal/lv_os_none.c
    ${src}/font/lv_font.c ${src}/font/lv_font_fmt_txt.c
    ${src}/font/lv_font_montserrat_14.c)
foreach(dir core display draw draw/sw draw/sw/blend indev layouts libs/bin_decoder
            misc misc/cache stdlib stdlib/builtin themes tick widgets/button widgets/label)
    file(GLOB group CONFIGURE_DEPENDS "${src}/${dir}/*.c")
    list(APPEND sources ${group})
endforeach()
add_library(maia_lvgl_probe STATIC ${sources})
target_include_directories(maia_lvgl_probe PRIVATE "${root}" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(maia_lvgl_probe PRIVATE LV_CONF_INCLUDE_SIMPLE=1)
target_compile_options(maia_lvgl_probe PRIVATE -Os -ffunction-sections -fdata-sections)
if(CMAKE_SYSTEM_NAME STREQUAL "Generic")
    target_compile_options(maia_lvgl_probe PRIVATE ${MAIA_TAB5_PRODUCT_RISCV_FLAGS})
    if(MAIA_PRODUCT_COMPACT)
        target_compile_options(maia_lvgl_probe PRIVATE -msave-restore)
    endif()
else()
    add_executable(lvgl_probe_test test.c)
    target_link_libraries(lvgl_probe_test PRIVATE maia_lvgl_probe m)
    add_test(NAME lvgl_probe_test COMMAND lvgl_probe_test)
    set_tests_properties(lvgl_probe_test PROPERTIES TIMEOUT 10)
endif()
