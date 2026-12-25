/**
 * @file main.cpp
 * @brief Sandbox 示例程序入口
 *
 * 默认启动 Breakout 示例；`--batch-test` 启动 ImGui 渲染批次压力测试场景。
 * 早先那些用来手工验证渲染/纹理的临时代码已删除，需要时请看 git 历史。
 *
 * 想验证 Entity 的效性检查（缺陷 P0-5）时，见同目录的 EntityValiditySelfTest.h，
 * 按该文件头部说明接两行即可，不要长期留在正式入口里。
 */

#include "BreakoutDemo/BreakoutApp.h"
#include "BatchTest/BatchTestApp.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <string_view>

#ifdef _DEBUG
#include <crtdbg.h>
#endif

namespace
{
    /// @brief 解析 `--batch-sprites` 的取值并钳到 [1, kMaxVisibleSprites]；非法输入返回 false（保留默认 500）。
    bool ParseVisibleSpriteCount(const char *text, uint32_t &out)
    {
        if (!text || *text == '\0')
        {
            return false;
        }
        const char *end = text + std::strlen(text);
        long long value = 0;
        const auto [ptr, ec] = std::from_chars(text, end, value);
        if (ec != std::errc{} || ptr != end)
        {
            return false;
        }
        out = static_cast<uint32_t>(std::clamp<long long>(value, 1, BatchTestApp::kMaxVisibleSprites));
        return true;
    }
}

int main(int argc, char **argv)
{
#ifdef _DEBUG
    // 开启 CRT 内存检测：程序退出时自动 dump 泄漏。
    // 需要在 VS 输出窗口查看；配合 _CRTDBG_MAP_ALLOC 还能显示泄漏点的文件与行号。
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif

    bool batchTest = false;
    uint32_t initialVisibleSprites = 500;
    for (int i = 1; i < argc; ++i)
    {
        const std::string_view arg = argv[i];
        if (arg == "--batch-test")
        {
            batchTest = true;
            continue;
        }

        const std::string_view flag = "--batch-sprites";
        if (arg == flag)
        {
            uint32_t parsed = 0;
            if (i + 1 < argc && ParseVisibleSpriteCount(argv[++i], parsed))
            {
                initialVisibleSprites = parsed;
            }
            else
            {
                std::fprintf(stderr, "Ignoring invalid %s value; using %u visible sprites.\n",
                             flag.data(), initialVisibleSprites);
            }
            continue;
        }
        if (arg.size() > flag.size() + 1 && arg.starts_with(flag) && arg[flag.size()] == '=')
        {
            const std::string value(arg.substr(flag.size() + 1));
            uint32_t parsed = 0;
            if (ParseVisibleSpriteCount(value.c_str(), parsed))
            {
                initialVisibleSprites = parsed;
            }
            else
            {
                std::fprintf(stderr, "Ignoring invalid %s value; using %u visible sprites.\n",
                             flag.data(), initialVisibleSprites);
            }
        }
    }

    if (batchTest)
    {
        BatchTestApp app(initialVisibleSprites);
        app.Run();
    }
    else
    {
        BreakoutApp app;
        app.Run();
    }

    return 0;
}
