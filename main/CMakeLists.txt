idf_component_register(
    SRCS
        "app_main.cpp"
        "rendering/rendering_core.cpp"
        "rendering/wfs_layout_scene_adapter.cpp"
        "storage/littlefs_volume.cpp"
        "storage/boot_storage_coordinator.cpp"
        "storage/active_face_metadata.cpp"
        "storage/active_face_metadata_store.cpp"
        "storage/nvs_active_face_metadata_backend.cpp"
        "storage/nvs_metadata_session.cpp"
        "storage/face_package_stager.cpp"
        "wfs/wfs1_package_source.cpp"
        "wfs/wfs1_posix_package_source.cpp"
        "wfs/wfs1_posix_package_writer.cpp"
        "wfs/wfs1_package_reader.cpp"
        "wfs/wfs1_json_validator.cpp"
        "wfs/wfs1_manifest_validator.cpp"
        "wfs/wfs1_layout_validator.cpp"
        "wfs/wfs1_package_verify.cpp"
        "wfs/wfs1_espidf_sha256.cpp"
    INCLUDE_DIRS "." "include" "wfs"
    REQUIRES arduino-esp32 mbedtls littlefs nvs_flash
)
