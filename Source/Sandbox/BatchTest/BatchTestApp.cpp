#include "BatchTestApp.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <filesystem>

#include <glad/glad.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include "Assets/AssetManager.h"
#include "Assets/ImageAsset.h"
#include "Core/Log.h"
#include "Core/Time.h"
#include "ECS/Component/SpriteRendererComponent.h"
#include "ECS/Component/TransformComponent.h"
#include "Graphics/Renderer2D.h"
#include "Scene/Scene.h"

#ifndef BAMBOO_BATCH_TEST_ASSET_DIR
#error "BAMBOO_BATCH_TEST_ASSET_DIR must be defined by Source/Sandbox/CMakeLists.txt"
#endif

namespace
{
    // Scene 默认相机是 1280x720 像素正交（中心在原点，x±640 / y±360）。
    // 网格只铺在 HUD 左侧列之外的区域，保证面板和精灵互不遮挡。
    constexpr float kViewportHalfWidth = 640.0f;
    constexpr float kViewportHalfHeight = 360.0f;
    constexpr float kHudColumnsScreenWidth = 396.0f; // 面板 16..388 + 间隙
    constexpr float kGridMargin = 28.0f;

    constexpr float kGridLeft = -kViewportHalfWidth + kHudColumnsScreenWidth; // -244
    constexpr float kGridRight = kViewportHalfWidth - kGridMargin;            // 612
    constexpr float kGridBottom = -kViewportHalfHeight + kGridMargin;         // -332
    constexpr float kGridTop = kViewportHalfHeight - kGridMargin;             // 332
    constexpr float kGridWidth = kGridRight - kGridLeft;
    constexpr float kGridHeight = kGridTop - kGridBottom;
    constexpr float kGridCenterX = (kGridLeft + kGridRight) * 0.5f;
    constexpr float kGridCenterY = (kGridTop + kGridBottom) * 0.5f;

    static_assert(BatchTestApp::kMaxVisibleSprites > BatchTestApp::kSpritesPerBatch,
                  "stress test needs more than one batch at maximum visible count");

    /// @brief BatchTest/Assets/ 下的真实测试图片（从 Source/BambooAssets/Texture2d 原样复制）；按索引轮转分配。
    constexpr std::array<const char *, 4> kTestTextureFiles = {
        "arrow.png", "armor.png", "awesomeface.png", "container.jpg",
    };
}

BatchTestApp::BatchTestApp(uint32_t initialVisibleSprites, const std::string &appName)
    : Application(appName)
{
    auto scene = GetSceneManager()->GetActiveScene();
    m_Sprites.reserve(kMaxVisibleSprites);
    LoadTestTextureImages();

    // 启动时一次性创建上限数量的实体；之后只切换 visible（以及重排网格），从不运行时销毁 ECS 实体。
    for (uint32_t i = 0; i < kMaxVisibleSprites; ++i)
    {
        Bamboo::Entity entity = scene->CreateEntity("BatchSprite");
        auto &sprite = entity.AddComponent<Bamboo::SpriteRendererComponent>();
        // 没有可用图片时保持无效 handle（白纹理回退），HUD 会明确报错，不假装图片加载成功。
        sprite.handle = m_TextureHandles.empty()
            ? Bamboo::AssetHandle{}
            : m_TextureHandles[i % m_TextureHandles.size()];
        sprite.color = Bamboo::Color::White; // 不 tint，保持图片原色便于观察
        sprite.size = { 1.0f, 1.0f };
        sprite.zorder = 0;
        sprite.opacity = 1.0f;
        sprite.visible = false;
        // uv 保持全零：每张图绘制整张纹理。
        m_Sprites.push_back(entity);
    }

    ArrangeSprites(std::clamp(initialVisibleSprites, 1u, kMaxVisibleSprites));

    BAMBOO_CORE_INFO("Batch stress test: {} ECS sprites created, {} visible; image textures {}/{} loaded, {} distinct in use; "
                     "capacity {} per batch, expected {} draw call(s).",
                     kMaxVisibleSprites, m_VisibleCount, m_TextureHandles.size(), kTestTextureFiles.size(),
                     std::min<uint32_t>(m_VisibleCount, static_cast<uint32_t>(m_TextureHandles.size())),
                     kSpritesPerBatch,
                     (m_VisibleCount + kSpritesPerBatch - 1) / kSpritesPerBatch);

    InitializeImGui();
}

BatchTestApp::~BatchTestApp()
{
    // GL 上下文与窗口此时仍存活（base 的 m_Window 在 base 析构里才销毁），在此安全释放 ImGui GL 资源。
    ShutdownImGui();
}

void BatchTestApp::InitializeImGui()
{
    auto *window = static_cast<GLFWwindow *>(GetWindow()->GetNativeWindow());
    if (!window)
    {
        BAMBOO_CORE_ERROR("Batch stress test: no GLFW window, HUD disabled");
        return;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    // 不写 imgui.ini / 日志文件，不改变运行时目录；窗口位置与大小每次由代码固定。
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.Fonts->AddFontDefault();
    ImGui::StyleColorsDark();
    ImGuiStyle &style = ImGui::GetStyle();
    style.FontScaleMain = 1.3f;
    style.WindowRounding = 8.0f;
    style.FrameRounding = 4.0f;
    style.WindowBorderSize = 1.0f;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.075f, 0.086f, 0.105f, 0.96f);
    style.Colors[ImGuiCol_Border] = ImVec4(0.32f, 0.36f, 0.44f, 1.0f);
    style.Colors[ImGuiCol_TitleBg] = ImVec4(0.12f, 0.15f, 0.20f, 1.0f);
    style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.16f, 0.22f, 0.30f, 1.0f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.20f, 0.30f, 0.40f, 1.0f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.27f, 0.42f, 0.56f, 1.0f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.32f, 0.50f, 0.68f, 1.0f);

    if (!ImGui_ImplGlfw_InitForOpenGL(window, true))
    {
        BAMBOO_CORE_ERROR("Batch stress test: ImGui GLFW backend init failed, HUD disabled");
        ImGui::DestroyContext();
        return;
    }
    // 引擎上下文与 shader 统一使用 #version 450 core（OpenGL 4.5 core）。
    if (!ImGui_ImplOpenGL3_Init("#version 450 core"))
    {
        BAMBOO_CORE_ERROR("Batch stress test: ImGui OpenGL3 backend init failed, HUD disabled");
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        return;
    }

    m_ImGuiReady = true;
}

void BatchTestApp::ShutdownImGui()
{
    if (!m_ImGuiReady)
    {
        return;
    }
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    m_ImGuiReady = false;
}

void BatchTestApp::LoadTestTextureImages()
{
    Bamboo::AssetManager *assetManager = GetAssetManager().get();
    const std::filesystem::path assetDirectory(BAMBOO_BATCH_TEST_ASSET_DIR);

    for (const char *fileName : kTestTextureFiles)
    {
        // 编译期写入的是绝对路径；ResolveAssetPath 对绝对路径原样交给 stbi_load，不依赖运行时工作目录。
        std::filesystem::path path = assetDirectory / fileName;
        std::error_code error;
        if (!std::filesystem::is_regular_file(path, error))
        {
            BAMBOO_CORE_ERROR("Batch test image missing: {} (re-run CMake if the project moved)", path.string());
            m_FailedTextureFiles.emplace_back(fileName);
            continue;
        }

        Bamboo::Ref<Bamboo::ImageAsset> image = assetManager->Load<Bamboo::ImageAsset>(path);
        const bool imageLoaded = image && image->IsLoaded() && image->GetWidth() > 0 && image->GetHeight() > 0;
        const Bamboo::AssetHandle handle =
            imageLoaded ? assetManager->GetDatabase().GetHandle(path) : Bamboo::AssetHandle{};
        if (!imageLoaded || !handle.IsValid())
        {
            BAMBOO_CORE_ERROR("Batch test image failed to load: {} (asset={}, loaded={}, size={}x{}, handleValid={})",
                              path.string(), image ? "yes" : "null",
                              (image && image->IsLoaded()) ? "yes" : "no",
                              image ? image->GetWidth() : 0, image ? image->GetHeight() : 0,
                              handle.IsValid() ? "yes" : "no");
            m_FailedTextureFiles.emplace_back(fileName);
            continue;
        }

        m_TextureHandles.push_back(handle);
        m_LoadedTextureFiles.emplace_back(fileName);
        BAMBOO_CORE_INFO("Batch test image loaded: {} ({}x{}, handle={})",
                         path.string(), image->GetWidth(), image->GetHeight(), handle.GetUUID().Value());
    }

    if (m_TextureHandles.size() != kTestTextureFiles.size())
    {
        BAMBOO_CORE_ERROR("Batch test: only {} of {} image textures are usable; sprites use the loaded images or white fallback.",
                          m_TextureHandles.size(), kTestTextureFiles.size());
    }
}

void BatchTestApp::Run()
{
    if (!m_ImGuiReady)
    {
        BAMBOO_CORE_ERROR("Batch stress test: HUD unavailable, running without overlay");
        Application::Run();
        return;
    }

    auto *window = static_cast<GLFWwindow *>(GetWindow()->GetNativeWindow());
    auto scene = GetSceneManager()->GetActiveScene();

    Bamboo::Time::Initialize();
    while (IsRunning())
    {
        glfwPollEvents();
        if (!IsRunning() || !window || glfwWindowShouldClose(window))
        {
            break;
        }

        Bamboo::Time::Update();

        // 场景渲染 + Renderer2D::EndScene 在本调用内完成；之后本帧统计仍可读。
        scene->Update(Bamboo::Time::GetDeltaTime());

        // ImGui_ImplGlfw 已安装输入回调并链接到引擎原有回调，这里只负责每帧的 UI 提交。
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        DrawHud();
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        for (GLenum error = glGetError(); error != GL_NO_ERROR; error = glGetError())
        {
            m_LastGlError = static_cast<uint32_t>(error);
            ++m_GlErrorCount;
        }

        // 首帧把真实统计落到日志，方便无截图的构建/冒烟验证；HUD 才是日常读数入口。
        if (m_LogFirstFrameStats)
        {
            const Bamboo::Renderer2D::Statistics stats = Bamboo::Renderer2D::GetStatistics();
            const uint32_t expected = (m_VisibleCount + kSpritesPerBatch - 1) / kSpritesPerBatch;
            const bool ok = stats.Sprites == m_VisibleCount && stats.DrawCalls == expected &&
                            stats.Batches == expected;
            const uint32_t loadedTextureCount = static_cast<uint32_t>(m_TextureHandles.size());
            BAMBOO_CORE_INFO("Batch test frame 1: visible={} expectedDrawCalls={} DrawCalls={} Batches={} Sprites={} "
                             "textureCount={} distinctTextures={} TextureBindings={} batching={} glErrors={}",
                             m_VisibleCount, expected, stats.DrawCalls, stats.Batches, stats.Sprites,
                             loadedTextureCount, std::min(m_VisibleCount, loadedTextureCount),
                             stats.TextureBindings, ok ? "OK" : "MISMATCH", m_GlErrorCount);
            m_LogFirstFrameStats = false;
        }

        glfwSwapBuffers(window);
    }
}

void BatchTestApp::ArrangeSprites(uint32_t visibleCount)
{
    m_VisibleCount = std::min(visibleCount, kMaxVisibleSprites);

    if (m_VisibleCount == 0)
    {
        m_GridColumns = 0;
        m_GridRows = 0;
        m_SpriteSize = 0.0f;
    }
    else
    {
        // 按可用区域的宽高比选择列数，让精灵尽量接近正方形并铺满整个网格区。
        const double areaAspect = static_cast<double>(kGridWidth) / static_cast<double>(kGridHeight);
        const uint32_t columns = std::max<uint32_t>(
            1, static_cast<uint32_t>(std::ceil(std::sqrt(static_cast<double>(m_VisibleCount) * areaAspect))));
        const uint32_t rows = (m_VisibleCount + columns - 1) / columns;
        const float cellWidth = kGridWidth / static_cast<float>(columns);
        const float cellHeight = kGridHeight / static_cast<float>(rows);
        m_GridColumns = columns;
        m_GridRows = rows;
        m_SpriteSize = std::clamp(std::min(cellWidth, cellHeight) * 0.72f, 1.5f, 44.0f);
    }

    for (uint32_t i = 0; i < m_Sprites.size(); ++i)
    {
        auto &sprite = m_Sprites[i].GetComponent<Bamboo::SpriteRendererComponent>();
        sprite.visible = i < m_VisibleCount;
        if (!sprite.visible)
        {
            continue;
        }

        const uint32_t row = i / m_GridColumns;
        const uint32_t column = i % m_GridColumns;
        const uint32_t rowItemCount = std::min<uint32_t>(m_GridColumns, m_VisibleCount - row * m_GridColumns);
        const float cellWidth = kGridWidth / static_cast<float>(m_GridColumns);
        const float cellHeight = kGridHeight / static_cast<float>(m_GridRows);

        // 每行（包括最后一行不满的行）在水平方向居中；row 0 在最上方。
        auto &transform = m_Sprites[i].GetComponent<Bamboo::TransformComponent>();
        const float x = kGridCenterX +
            (static_cast<float>(column) - (static_cast<float>(rowItemCount) - 1.0f) * 0.5f) * cellWidth;
        const float y = kGridCenterY +
            (static_cast<float>(m_GridRows - 1) * 0.5f - static_cast<float>(row)) * cellHeight;
        transform.position = { x, y, 0.0f };
        sprite.size = { m_SpriteSize, m_SpriteSize };
    }
}

void BatchTestApp::DrawHud()
{
    const Bamboo::Renderer2D::Statistics stats = Bamboo::Renderer2D::GetStatistics();
    const uint32_t expectedDrawCalls = (m_VisibleCount + kSpritesPerBatch - 1) / kSpritesPerBatch;
    const int64_t savedDrawCalls =
        static_cast<int64_t>(m_VisibleCount) - static_cast<int64_t>(stats.DrawCalls);
    const bool batchingOk = stats.Sprites == m_VisibleCount &&
                            stats.DrawCalls == expectedDrawCalls &&
                            stats.Batches == expectedDrawCalls;
    const uint32_t loadedTextureCount = static_cast<uint32_t>(m_TextureHandles.size());
    const uint32_t expectedTextureCount = static_cast<uint32_t>(kTestTextureFiles.size());
    const bool allImagesLoaded = loadedTextureCount == expectedTextureCount;
    // 所有可见精灵按 i % loadedTextureCount 轮转分配 handle：前 min(visible, loaded) 个索引必然覆盖全部已加载图片。
    const uint32_t distinctTexturesInUse = std::min(m_VisibleCount, loadedTextureCount);

    ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(372.0f, 0.0f), ImGuiCond_Always);
    ImGui::Begin("Bamboo - Batch Stress Test", nullptr,
                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_NoSavedSettings);

    ImGui::Text("Visible Sprites: %u / %u", m_VisibleCount, kMaxVisibleSprites);
    int sliderValue = static_cast<int>(m_VisibleCount);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::SliderInt("##visible_count", &sliderValue, 0, static_cast<int>(kMaxVisibleSprites), "%d visible",
                         ImGuiSliderFlags_AlwaysClamp))
    {
        ArrangeSprites(static_cast<uint32_t>(std::clamp(sliderValue, 0, static_cast<int>(kMaxVisibleSprites))));
    }

    if (ImGui::Button("-100", ImVec2(80.0f, 0.0f)))
    {
        ArrangeSprites(m_VisibleCount > 100 ? m_VisibleCount - 100 : 0);
    }
    ImGui::SameLine();
    if (ImGui::Button("+100", ImVec2(80.0f, 0.0f)))
    {
        ArrangeSprites(std::min(m_VisibleCount + 100, kMaxVisibleSprites));
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset 500", ImVec2(124.0f, 0.0f)))
    {
        ArrangeSprites(500);
    }

    ImGui::TextUnformatted("Presets:");
    ImGui::SameLine();
    if (ImGui::Button("300"))
    {
        ArrangeSprites(300);
    }
    ImGui::SameLine();
    if (ImGui::Button("500"))
    {
        ArrangeSprites(500);
    }
    ImGui::SameLine();
    if (ImGui::Button("1000"))
    {
        ArrangeSprites(1000);
    }
    ImGui::SameLine();
    if (ImGui::Button("2000"))
    {
        ArrangeSprites(2000);
    }

    ImGui::SeparatorText("Frame Statistics");
    if (ImGui::BeginTable("batch_stats", 2,
                          ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV))
    {
        ImGui::TableSetupColumn("Metric", ImGuiTableColumnFlags_WidthStretch, 1.55f);
        ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 1.0f);

        const auto statRow = [](const char *label, uint32_t value)
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(label);
            ImGui::TableNextColumn();
            ImGui::Text("%u", value);
        };

        statRow("Frame DrawCalls", stats.DrawCalls);
        statRow("Batches", stats.Batches);
        statRow("Submitted Sprites", stats.Sprites);

        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted("Expected DrawCalls");
        ImGui::TableNextColumn();
        ImGui::Text("%u", expectedDrawCalls);

        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted("Saved draw calls");
        ImGui::TableNextColumn();
        ImGui::Text("%lld", static_cast<long long>(savedDrawCalls));

        statRow("Texture Bindings", stats.TextureBindings);

        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted("Quads / Triangles");
        ImGui::TableNextColumn();
        ImGui::Text("%u / %u", stats.Quads, stats.Triangles);

        ImGui::EndTable();
    }
    ImGui::TextWrapped("Expected DrawCalls = ceil(%u / %u) = %u", m_VisibleCount, kSpritesPerBatch, expectedDrawCalls);

    ImGui::SeparatorText("Batching Verdict");
    if (batchingOk)
    {
        ImGui::TextColored(ImVec4(0.35f, 0.95f, 0.48f, 1.0f), "BATCHING OK");
        ImGui::TextWrapped("All %u images fit 31 usable slots; 100 sprites per draw (32 incl. white).", expectedTextureCount);
    }
    else
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.36f, 0.36f, 1.0f));
        ImGui::TextUnformatted("BATCH MISMATCH");
        ImGui::TextWrapped("Sprites %u (want %u); DrawCalls %u, Batches %u (want %u each). UI edits apply on the next frame.",
                           stats.Sprites, m_VisibleCount, stats.DrawCalls, stats.Batches, expectedDrawCalls);
        ImGui::PopStyleColor();
    }

    ImGui::SeparatorText("Textures");
    if (allImagesLoaded)
    {
        ImGui::TextColored(ImVec4(0.35f, 0.95f, 0.48f, 1.0f), "Image Textures: %u loaded", loadedTextureCount);
        std::string loadedNames;
        for (const std::string &name : m_LoadedTextureFiles)
        {
            if (!loadedNames.empty())
            {
                loadedNames += ", ";
            }
            loadedNames += name;
        }
        ImGui::TextWrapped("Loaded: %s", loadedNames.c_str());
    }
    else
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.36f, 0.36f, 1.0f));
        ImGui::Text("Image Textures: %u / %u loaded - LOAD FAILED", loadedTextureCount, expectedTextureCount);
        std::string failedNames;
        for (const std::string &name : m_FailedTextureFiles)
        {
            if (!failedNames.empty())
            {
                failedNames += ", ";
            }
            failedNames += name;
        }
        if (loadedTextureCount == 0)
        {
            ImGui::TextWrapped("Missing: %s. No images available - white fallback in use.", failedNames.c_str());
        }
        else
        {
            ImGui::TextWrapped("Missing: %s. Using the %u available image(s).", failedNames.c_str(), loadedTextureCount);
        }
        ImGui::PopStyleColor();
    }
    ImGui::Text("Distinct textures in use: %u / %u", distinctTexturesInUse, loadedTextureCount);

    ImGui::Separator();
    ImGui::TextUnformatted("Saved = visible - DrawCalls");
    if (m_GlErrorCount > 0)
    {
        ImGui::TextColored(ImVec4(1.0f, 0.36f, 0.36f, 1.0f), "FPS: %.1f   GL errors: %u (last 0x%X)",
                           ImGui::GetIO().Framerate, m_GlErrorCount, m_LastGlError);
    }
    else
    {
        ImGui::Text("FPS: %.1f   GL errors: %u", ImGui::GetIO().Framerate, m_GlErrorCount);
    }
    ImGui::TextWrapped("%u ECS sprites, only visible toggled. Images rotate by index; no tint.",
                       kMaxVisibleSprites);

    ImGui::End();
}
