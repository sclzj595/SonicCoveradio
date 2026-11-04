# ====== SonicCoveradio 测试基础设施 ======
# 对齐 docs/12_testing.md：Qt Test 框架，测试位置 client-qt-desktop/tests/
#
# 测试目标：
#   - tst_playlistmodel : PlaylistModel QAIM 契约 + Phase 4 removeByMusicId
#   - tst_playlistqueue : PlaylistQueue Phase 1 insertAfterCurrent D-2-C 去重
#   - tst_songcontextmenu : SongContextMenu Phase 2-4 信号发射 + 菜单结构

find_package(Qt6 REQUIRED COMPONENTS Test Widgets)

# ★ 将测试可执行文件输出到主程序所在目录（该目录已由 windeployqt 部署 Qt 运行时 DLL）
#   VS 多配置生成器会自动在 CMAKE_BINARY_DIR 下添加 Debug/Release 子目录，
#   与主程序 SonicCoveradio.exe 输出位置一致（build/Debug/）。
set(TEST_OUTPUT_DIR "${CMAKE_BINARY_DIR}")

# ★ windeployqt 路径：从 Qt6::windeployqt 目标获取（Qt6 CMake 提供）
#   测试可执行文件依赖 Qt6Test.dll，主程序的 windeployqt 不会部署它
#   （主程序未链接 Qt6Test），故每个测试目标单独执行 windeployqt。
#   ★ 根据构建配置自动选择 --debug / --release：
#     VS 多配置生成器有 Debug/Release/RelWithDebInfo 等配置，使用 $<CONFIG> 生成器表达式
#     避免在 Release 配置下错误部署 *d.dll 调试版本（导致 VS MSB3073 退出代码 1）
#   --no-compiler-runtime：跳过 VC++ 运行时检测，避免 VCINSTALLDIR 未设置时的警告
#   --no-translations / --no-system-d3d-compiler / --no-virtualkeyboard / --no-opengl-sw：
#     与主程序 windeployqt 保持一致，精简部署体积
#   对齐 docs/10_build_system.md：测试可执行文件与主程序共享 Qt 运行时部署目录
get_target_property(_WINDEPLOYQT_PATH Qt6::windeployqt IMPORTED_LOCATION)
if(NOT _WINDEPLOYQT_PATH)
    message(WARNING "Qt6::windeployqt target not found; test DLL deployment skipped. "
                    "Tests may fail at runtime with STATUS_DLL_NOT_FOUND.")
endif()

# ★ windeployqt 配置参数：根据 CMAKE_BUILD_TYPE 或 VS 配置自动选择
#   Debug 配置 → --debug（部署 *d.dll）
#   其他配置   → --release（部署无 d 后缀的 DLL）
#   使用生成器表达式确保 VS 多配置生成器正确工作
set(_WINDEPLOYQT_CONFIG "$<$<CONFIG:Debug>:--debug>$<$<NOT:$<CONFIG:Debug>>:--release>")

# ====== tst_playlistmodel ======
add_executable(tst_playlistmodel
    unit/tst_playlistmodel.cpp
    ../src/ui/PlaylistModel.cpp
)
target_include_directories(tst_playlistmodel PRIVATE
    ../src
    ../src/utils
)
target_link_libraries(tst_playlistmodel PRIVATE
    Qt6::Test
    Qt6::Widgets
    Qt6::Core
)
set_target_properties(tst_playlistmodel PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${TEST_OUTPUT_DIR})
if(_WINDEPLOYQT_PATH)
    add_custom_command(TARGET tst_playlistmodel POST_BUILD
        COMMAND "${_WINDEPLOYQT_PATH}" ${_WINDEPLOYQT_CONFIG}
                --no-compiler-runtime
                --no-translations --no-system-d3d-compiler
                --no-virtualkeyboard --no-opengl-sw
                "$<TARGET_FILE:tst_playlistmodel>"
        COMMENT "Running windeployqt for tst_playlistmodel (deploy Qt6Test DLL)"
    )
endif()
add_test(NAME PlaylistModelTest COMMAND tst_playlistmodel)

# ====== tst_playlistqueue ======
add_executable(tst_playlistqueue
    unit/tst_playlistqueue.cpp
    ../src/domain/PlaybackModels.cpp
)
target_include_directories(tst_playlistqueue PRIVATE
    ../src
    ../src/utils
)
target_link_libraries(tst_playlistqueue PRIVATE
    Qt6::Test
    Qt6::Core
)
set_target_properties(tst_playlistqueue PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${TEST_OUTPUT_DIR})
if(_WINDEPLOYQT_PATH)
    add_custom_command(TARGET tst_playlistqueue POST_BUILD
        COMMAND "${_WINDEPLOYQT_PATH}" ${_WINDEPLOYQT_CONFIG}
                --no-compiler-runtime
                --no-translations --no-system-d3d-compiler
                --no-virtualkeyboard --no-opengl-sw
                "$<TARGET_FILE:tst_playlistqueue>"
        COMMENT "Running windeployqt for tst_playlistqueue (deploy Qt6Test DLL)"
    )
endif()
add_test(NAME PlaylistQueueTest COMMAND tst_playlistqueue)

# ====== tst_songcontextmenu ======
add_executable(tst_songcontextmenu
    unit/tst_songcontextmenu.cpp
    ../src/ui/menu/SongContextMenu.cpp
)
target_include_directories(tst_songcontextmenu PRIVATE
    ../src
    ../src/utils
)
target_link_libraries(tst_songcontextmenu PRIVATE
    Qt6::Test
    Qt6::Widgets
    Qt6::Core
)
set_target_properties(tst_songcontextmenu PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${TEST_OUTPUT_DIR})
if(_WINDEPLOYQT_PATH)
    add_custom_command(TARGET tst_songcontextmenu POST_BUILD
        COMMAND "${_WINDEPLOYQT_PATH}" ${_WINDEPLOYQT_CONFIG}
                --no-compiler-runtime
                --no-translations --no-system-d3d-compiler
                --no-virtualkeyboard --no-opengl-sw
                "$<TARGET_FILE:tst_songcontextmenu>"
        COMMENT "Running windeployqt for tst_songcontextmenu (deploy Qt6Test DLL)"
    )
endif()
add_test(NAME SongContextMenuTest COMMAND tst_songcontextmenu)

# ====== tst_playbacksession ======
add_executable(tst_playbacksession
    unit/tst_playbacksession.cpp
    ../src/domain/PlaybackSession.cpp
    ../src/domain/PlaybackModels.cpp
)
target_include_directories(tst_playbacksession PRIVATE
    ../src
    ../src/utils
)
target_link_libraries(tst_playbacksession PRIVATE
    Qt6::Test
    Qt6::Core
)
set_target_properties(tst_playbacksession PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${TEST_OUTPUT_DIR})
if(_WINDEPLOYQT_PATH)
    add_custom_command(TARGET tst_playbacksession POST_BUILD
        COMMAND "${_WINDEPLOYQT_PATH}" ${_WINDEPLOYQT_CONFIG}
                --no-compiler-runtime
                --no-translations --no-system-d3d-compiler
                --no-virtualkeyboard --no-opengl-sw
                "$<TARGET_FILE:tst_playbacksession>"
        COMMENT "Running windeployqt for tst_playbacksession (deploy Qt6Test DLL)"
    )
endif()
add_test(NAME PlaybackSessionTest COMMAND tst_playbacksession)

# ====== tst_retrypolicy ======
add_executable(tst_retrypolicy
    unit/tst_retrypolicy.cpp
    ../src/domain/PlaybackModels.cpp
)
target_include_directories(tst_retrypolicy PRIVATE
    ../src
    ../src/utils
)
target_link_libraries(tst_retrypolicy PRIVATE
    Qt6::Test
    Qt6::Core
)
set_target_properties(tst_retrypolicy PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${TEST_OUTPUT_DIR})
if(_WINDEPLOYQT_PATH)
    add_custom_command(TARGET tst_retrypolicy POST_BUILD
        COMMAND "${_WINDEPLOYQT_PATH}" ${_WINDEPLOYQT_CONFIG}
                --no-compiler-runtime
                --no-translations --no-system-d3d-compiler
                --no-virtualkeyboard --no-opengl-sw
                "$<TARGET_FILE:tst_retrypolicy>"
        COMMENT "Running windeployqt for tst_retrypolicy (deploy Qt6Test DLL)"
    )
endif()
add_test(NAME RetryPolicyTest COMMAND tst_retrypolicy)
