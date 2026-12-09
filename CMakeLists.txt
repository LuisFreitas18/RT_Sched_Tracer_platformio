idf_component_register(
    SRCS "src/rt_sched_tracer.cpp" "src/wd_port.cpp"
    INCLUDE_DIRS "include"
    REQUIRES esp_timer freertos
)