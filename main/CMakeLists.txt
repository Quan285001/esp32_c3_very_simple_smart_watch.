idf_component_register(
    SRCS
        "app_main.cpp"
        "wfs/wfs1_package_reader.cpp"
    INCLUDE_DIRS "." "include" "wfs"
    REQUIRES arduino-esp32
)
