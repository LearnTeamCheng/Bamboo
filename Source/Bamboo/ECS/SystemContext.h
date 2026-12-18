#pragma once
namespace Bamboo
{
    class World;
    class AssetManager;

    /// @brief 系统执行时需要访问的外部依赖。
    ///
    /// assetManager 是**可空**的：不解析资源的系统（Transform/Physics/Camera）不关心它，
    /// 只有收集/渲染系统需要（把组件里的 AssetHandle 解析成可绘制资源）。
    /// 用指针而不是引用，是为了让"不需要资源"的系统不被迫依赖资源系统。
    struct SystemContext
    {
        World &world;
        AssetManager *assetManager{nullptr};
    };
};
