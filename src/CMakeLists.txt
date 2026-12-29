file(READ "${CMAKE_CURRENT_LIST_DIR}/../InSight.html" INSIGHT_PAGE)
configure_file(
    "${CMAKE_CURRENT_LIST_DIR}/page_template.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/insight_page.h"
    @ONLY
)

idf_component_register(
    SRCS "main.cpp"
    INCLUDE_DIRS "." "${CMAKE_CURRENT_BINARY_DIR}"
    REQUIRES coco_detect esp32-camera esp_event esp_http_server esp_netif esp_wifi led_strip nvs_flash
)

target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
