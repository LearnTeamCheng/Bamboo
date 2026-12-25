#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Assets/AssetHandle.h"
#include "ECS/Entity.h"
#include "Game/Application.h"

/// @brief 渲染批次压力测试场景：数百个真实图片精灵（4 张图片轮转）铺成网格，ImGui HUD 实时对照实际绘制统计。
///
/// 只使用 Application 的公开访问器；自定义 Run() 在 Scene::Update 之后、swap 之前画 HUD，
/// 不改引擎主循环，也不影响默认的 BreakoutApp。图片目录由 CMake 的 BAMBOO_BATCH_TEST_ASSET_DIR 提供。
class BatchTestApp final : public Bamboo::Application
{
public:
    static constexpr uint32_t kMaxVisibleSprites = 2000;
    static constexpr uint32_t kSpritesPerBatch = 100;

    explicit BatchTestApp(uint32_t initialVisibleSprites = 500,
                          const std::string &appName = "Bamboo Batch Test");
    ~BatchTestApp() override;

    /// @brief 自定义主循环：glfwPollEvents → Scene::Update → ImGui HUD → glfwSwapBuffers。
    ///
    /// 刻意不调用 Window::Update()：它把 poll 与 swap 绑在一起，HUD 无法画在 swap 之前。
    /// 隐藏（非 override）Application::Run()；main 里只有 --batch-test 才构造本类。
    void Run();

private:
    void InitializeImGui();
    void ShutdownImGui();
    void LoadTestTextureImages();
    void ArrangeSprites(uint32_t visibleCount);
    void DrawHud();

    std::vector<Bamboo::Entity> m_Sprites;
    /// @brief 成功加载的 4 张测试图（顺序固定）；加载失败的文件名留在 m_FailedTextureFiles 供 HUD/日志。
    std::vector<Bamboo::AssetHandle> m_TextureHandles;
    std::vector<std::string> m_LoadedTextureFiles;
    std::vector<std::string> m_FailedTextureFiles;
    uint32_t m_VisibleCount{0};
    bool m_ImGuiReady{false};

    uint32_t m_GridColumns{0};
    uint32_t m_GridRows{0};
    float m_SpriteSize{0.0f};

    uint32_t m_GlErrorCount{0};
    uint32_t m_LastGlError{0};
    bool m_LogFirstFrameStats{true};
};
