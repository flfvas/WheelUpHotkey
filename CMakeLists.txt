cmake_minimum_required(VERSION 3.16)

project(WheelUpHotkey VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 自动处理 MOC, UIC, RCC
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# 查找 Qt6 组件
find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

# 添加可执行文件
add_executable(WheelUpHotkey
    main.cpp
)

# 链接 Qt6 库
target_link_libraries(WheelUpHotkey
    Qt6::Core
    Qt6::Widgets
)

# Windows 特定设置
if(WIN32)
    # 设置为 Windows GUI 应用程序（不显示控制台窗口）
    set_target_properties(WheelUpHotkey PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
endif()

# 设置输出目录
set_target_properties(WheelUpHotkey PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# 部署 Qt 依赖（可选，方便分发）
if(WIN32)
    # 添加 windeployqt 支持
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${Qt6_DIR}/../../../bin")
    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET WheelUpHotkey POST_BUILD
            COMMAND ${WINDEPLOYQT_EXECUTABLE}
                --no-translations
                --no-system-d3d-compiler
                --no-opengl-sw
                "$<TARGET_FILE:WheelUpHotkey>"
            COMMENT "Running windeployqt..."
        )
    endif()
endif()
