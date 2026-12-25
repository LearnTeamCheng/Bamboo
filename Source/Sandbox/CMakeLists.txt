file(GLOB_RECURSE SANDBOX_SRC CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/*.h
)

add_executable(Sandbox ${SANDBOX_SRC})

target_include_directories(Sandbox PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(Sandbox PRIVATE Bamboo imgui)

# BatchTest 的真实图片素材目录：编译期写入绝对路径，运行时直接读仓库内文件。
# 目录移动/换机器后需要重新运行 CMake；Bamboo 自身的 BAMBOO_ASSET_ROOT 也是同样约定。
file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/BatchTest/Assets" BAMBOO_BATCH_TEST_ASSET_DIR)
target_compile_definitions(Sandbox PRIVATE BAMBOO_BATCH_TEST_ASSET_DIR="${BAMBOO_BATCH_TEST_ASSET_DIR}")

# 让 VS 按磁盘目录显示文件夹结构
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${SANDBOX_SRC})
