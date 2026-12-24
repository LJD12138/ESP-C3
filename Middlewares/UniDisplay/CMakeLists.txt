# UniDisplay组件CMakeLists.txt
# 功能：通用跨平台显示核心框架 (页面注册/场景调度/页面栈/背光息屏/轮询引擎)

idf_component_register(
    SRCS
        "uni_disp_core.c"
        "uni_disp_event.c"
        "uni_disp_nav.c"
        "uni_disp_power.c"
        "uni_disp_scene.c"
    INCLUDE_DIRS
        "."
        "../../main"
        "../../Hardware"
    REQUIRES
        freertos
        main
)
