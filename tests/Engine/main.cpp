void run_scene_tests();
void run_scene_manager_tests();
void run_scene_registry_tests();
void run_services_tests();
void run_events_tests();
void run_input_tests();
void run_engine_tests();
void run_data_scene_tests();
void run_game_catalog_tests();
void run_uuid_tests();
void run_name_tests();
void run_serialize_value_tests();
void run_load_value_tests();
void run_load_value_range_tests();
void run_locale_tests();
void run_serialize_world_tests();
void run_load_world_tests();
void run_file_tests();
void run_texture_cache_tests();
void run_render_service_tests();
void run_draw_system_catalog_tests();
void run_draw_pass_tests();

int main()
{
    run_scene_tests();
    run_scene_manager_tests();
    run_scene_registry_tests();
    run_services_tests();
    run_events_tests();
    run_input_tests();
    run_engine_tests();
    run_data_scene_tests();
    run_game_catalog_tests();
    run_uuid_tests();
    run_name_tests();
    run_serialize_value_tests();
    run_load_value_tests();
    run_load_value_range_tests();
    run_locale_tests();
    run_serialize_world_tests();
    run_load_world_tests();
    run_file_tests();
    run_texture_cache_tests();
    run_render_service_tests();
    run_draw_system_catalog_tests();
    run_draw_pass_tests();
}
