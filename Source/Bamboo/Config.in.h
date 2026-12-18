#pragma once

#include <filesystem>
#include <string>

/// 资源根目录（配置时由 CMake 烤入的绝对路径）
#define BAMBOO_ASSET_ROOT "@BAMBOO_ASSET_ROOT_ABS@"

namespace Bamboo
{
    /// @brief 把"资源路径"解析成实际可打开的文件路径。
    ///
    /// 为什么需要它：运行时的工作目录是**可执行文件所在目录**（Source/build/bin/Debug），
    /// 而资源在仓库的 Source/BambooAssets 下，两者没有相对关系 ——
    /// 直接用相对路径 stbi_load / ifstream 会找不到文件。
    ///
    /// 兼容两种写法（历史上两种都出现过）：
    ///   "Texture2d/foo.png"              → <root>/Texture2d/foo.png
    ///   "BambooAssets/Texture2d/foo.png" → <root>/Texture2d/foo.png（剥掉重复的根段）
    /// 已经是绝对路径的原样返回。
    inline std::filesystem::path ResolveAssetPath(const std::filesystem::path &path)
    {
        if (path.is_absolute())
        {
            return path;
        }

        std::filesystem::path relative = path;
        if (!relative.empty())
        {
            const auto first = relative.begin()->string();
            if (first == "BambooAssets")
            {
                relative = relative.lexically_relative(first);
            }
        }

        return std::filesystem::path(BAMBOO_ASSET_ROOT) / relative;
    }
}
