#define GLFW_INCLUDE_NONE
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <gtest/gtest.h>

#include "Assets/AssetHandle.h"
#include "Graphics/Camera.h"
#include "Graphics/ITextureSource.h"
#include "Graphics/Renderer.h"
#include "Graphics/Renderer2D.h"
#include "Graphics/RendererCommand.h"
#include "Graphics/Texture.h"
#include "Math/Color.h"
#include "Math/Matrix4.h"
#include "Math/Vector2.h"
#include "Math/Vector3.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

namespace
{
    using namespace Bamboo;

    constexpr int kSize = 64;
    constexpr int kCenter = kSize / 2;

    Bamboo::AssetHandle MakeHandle(uint64_t id)
    {
        return Bamboo::AssetHandle(Bamboo::UUID(id));
    }

    struct Pixel
    {
        unsigned char r{0};
        unsigned char g{0};
        unsigned char b{0};
        unsigned char a{0};
    };

    Pixel ReadPixel(int x, int y)
    {
        Pixel pixel;
        glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &pixel);
        return pixel;
    }

    void ExpectPixelNear(const Pixel &pixel, int r, int g, int b, int a, int tolerance = 2)
    {
        EXPECT_NEAR(static_cast<int>(pixel.r), r, tolerance);
        EXPECT_NEAR(static_cast<int>(pixel.g), g, tolerance);
        EXPECT_NEAR(static_cast<int>(pixel.b), b, tolerance);
        EXPECT_NEAR(static_cast<int>(pixel.a), a, tolerance);
    }

    Ref<Texture2D> MakeSolidTexture(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        Ref<Texture2D> texture = Texture2D::Create(TextureSpecification{});
        uint8_t pixel[4] = {r, g, b, a};
        texture->SetData(pixel, sizeof(pixel));
        return texture;
    }

    Ref<Texture2D> MakeAtlasTexture()
    {
        TextureSpecification spec;
        spec.Width = 2;
        spec.Height = 1;
        Ref<Texture2D> texture = Texture2D::Create(spec);
        uint8_t pixels[8] = {255, 0, 0, 255, 0, 0, 255, 255};
        texture->SetData(pixels, sizeof(pixels));
        return texture;
    }

    /// 测试用纹理来源：白纹理归它持有（模拟 AssetManager），handle 1/2/3 为红/蓝/红蓝图集。
    class TestTextureSource : public ITextureSource
    {
    public:
        Ref<Texture2D> white;
        Ref<Texture2D> red;
        Ref<Texture2D> blue;
        Ref<Texture2D> atlas;
        std::unordered_map<AssetHandle, Ref<Texture2D>> extras;
        bool returnNullForValid{false};

        void Register(const AssetHandle &handle, Ref<Texture2D> texture)
        {
            extras[handle] = std::move(texture);
        }

        Texture *GetTexture(AssetHandle handle) override
        {
            if (!handle.IsValid())
                return white.get();
            if (returnNullForValid)
                return nullptr;
            if (handle == MakeHandle(1))
                return red.get();
            if (handle == MakeHandle(2))
                return blue.get();
            if (handle == MakeHandle(3))
                return atlas.get();
            auto it = extras.find(handle);
            if (it != extras.end())
                return it->second.get();
            return white.get();
        }
    };

    /// 真实 GL 回归：独立隐藏 GLFW 窗口 + 64x64 FBO，直接走 Renderer/Renderer2D 公共入口。
    /// 需要真实 OpenGL 4.5 上下文，属于 opt-in BambooGLTests，不混入 CPU headless 测试。
    class RenderGLProbe : public ::testing::Test
    {
    protected:
        static inline GLFWwindow *s_Window = nullptr;
        static inline bool s_GlfwInitialized = false;
        static inline GLuint s_Fbo = 0;
        static inline GLuint s_ColorTexture = 0;
        static inline GLuint s_DepthRenderbuffer = 0;
        static inline std::unique_ptr<TestTextureSource> s_Source;
        static inline std::string s_InitError;

        static void TearDownContext()
        {
            // 纹理由资源层替身持有，先在上下文仍存活时释放。
            s_Source.reset();
            if (s_Fbo != 0)
            {
                glDeleteFramebuffers(1, &s_Fbo);
                s_Fbo = 0;
            }
            if (s_ColorTexture != 0)
            {
                glDeleteTextures(1, &s_ColorTexture);
                s_ColorTexture = 0;
            }
            if (s_DepthRenderbuffer != 0)
            {
                glDeleteRenderbuffers(1, &s_DepthRenderbuffer);
                s_DepthRenderbuffer = 0;
            }
            if (s_Window != nullptr)
            {
                glfwDestroyWindow(s_Window);
                s_Window = nullptr;
            }
            if (s_GlfwInitialized)
            {
                glfwTerminate();
                s_GlfwInitialized = false;
            }
        }

        static void SetUpTestSuite()
        {
            if (!glfwInit())
            {
                s_InitError = "glfwInit failed";
                return;
            }
            s_GlfwInitialized = true;

            glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
            glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
            glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
            glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
            s_Window = glfwCreateWindow(kSize, kSize, "BambooGLProbe", nullptr, nullptr);
            if (s_Window == nullptr)
            {
                s_InitError = "glfwCreateWindow failed for OpenGL 4.5 core";
                TearDownContext();
                return;
            }

            glfwMakeContextCurrent(s_Window);
            if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)))
            {
                s_InitError = "gladLoadGLLoader failed";
                TearDownContext();
                return;
            }

            glGenFramebuffers(1, &s_Fbo);
            glBindFramebuffer(GL_FRAMEBUFFER, s_Fbo);
            glGenTextures(1, &s_ColorTexture);
            glBindTexture(GL_TEXTURE_2D, s_ColorTexture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kSize, kSize, 0, GL_RGBA,
                         GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                                   s_ColorTexture, 0);
            glGenRenderbuffers(1, &s_DepthRenderbuffer);
            glBindRenderbuffer(GL_RENDERBUFFER, s_DepthRenderbuffer);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, kSize, kSize);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER,
                                      s_DepthRenderbuffer);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            {
                s_InitError = "offscreen framebuffer is incomplete";
                TearDownContext();
                return;
            }

            s_Source = std::make_unique<TestTextureSource>();
            s_Source->white = MakeSolidTexture(255, 255, 255, 255);
            s_Source->red = MakeSolidTexture(255, 0, 0, 255);
            s_Source->blue = MakeSolidTexture(0, 0, 255, 255);
            s_Source->atlas = MakeAtlasTexture();
            for (uint32_t i = 0; i < 32; ++i)
            {
                const uint8_t r = static_cast<uint8_t>((i + 1) * 7);
                s_Source->Register(MakeHandle(1000 + i), MakeSolidTexture(r, 0, 255 - r, 255));
            }
        }

        static void TearDownTestSuite()
        {
            TearDownContext();
        }

        static Camera MakeCamera()
        {
            Camera camera;
            camera.SetOrthographic(32.0f, -10.0f, 10.0f);
            camera.SetViewportSize(kSize, kSize);
            return camera;
        }

        void SetUp() override
        {
            ASSERT_TRUE(s_InitError.empty()) << s_InitError;
            ASSERT_NE(s_Window, nullptr);
            ASSERT_NE(s_Source, nullptr);

            s_Source->returnNullForValid = false;
            Renderer2D::Shutdown();
            Renderer2D::Init(s_Source.get());
            Renderer::Init();

            glBindFramebuffer(GL_FRAMEBUFFER, s_Fbo);
            glViewport(0, 0, kSize, kSize);
            RendererCommand::SetClearColor(Color(0.0f, 0.0f, 0.0f, 1.0f));
            RendererCommand::Clear();
        }

        void TearDown() override
        {
            Renderer2D::Shutdown();
            if (s_Source)
                s_Source->returnNullForValid = false;
        }

        static void ClearAndBegin(const Camera &camera)
        {
            RendererCommand::SetClearColor(Color(0.0f, 0.0f, 0.0f, 1.0f));
            RendererCommand::Clear();
            Renderer2D::BeginScene(camera);
        }
    };
}

TEST_F(RenderGLProbe, DepthOverlapLastDrawnQuadWins)
{
    const Camera camera = MakeCamera();
    ClearAndBegin(camera);
    const Matrix4 fullViewport = Matrix4::Scale(Bamboo::Vector3{64.0f, 64.0f, 1.0f});
    Renderer2D::DrawQuad(fullViewport, Color(1.0f, 0.0f, 0.0f, 1.0f));
    Renderer2D::DrawQuad(fullViewport, Color(0.0f, 0.0f, 1.0f, 1.0f));
    Renderer2D::EndScene();
    glFinish();

    ExpectPixelNear(ReadPixel(kCenter, kCenter), 0, 0, 255, 255);
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
}

TEST_F(RenderGLProbe, AlphaBlendStillWorksAfterDepthFix)
{
    const Camera camera = MakeCamera();
    ClearAndBegin(camera);
    const Matrix4 fullViewport = Matrix4::Scale(Bamboo::Vector3{64.0f, 64.0f, 1.0f});
    Renderer2D::DrawQuad(fullViewport, Color(1.0f, 0.0f, 0.0f, 1.0f));
    Renderer2D::DrawQuad(fullViewport, Color(0.0f, 0.0f, 1.0f, 0.5f));
    Renderer2D::EndScene();
    glFinish();

    // 红底上叠 50% 蓝：RGB=(128,0,128)，alpha=0.75(191)。
    ExpectPixelNear(ReadPixel(kCenter, kCenter), 128, 0, 128, 191, 3);
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
}

TEST_F(RenderGLProbe, WhiteTextureQuadPreservesColor)
{
    const Camera camera = MakeCamera();
    ClearAndBegin(camera);
    const Matrix4 fullViewport = Matrix4::Scale(Bamboo::Vector3{64.0f, 64.0f, 1.0f});
    Renderer2D::DrawQuad(fullViewport, Color(0.25f, 0.5f, 0.75f, 1.0f));
    Renderer2D::EndScene();
    glFinish();

    ExpectPixelNear(ReadPixel(kCenter, kCenter), 64, 128, 191, 255, 3);
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
}

TEST_F(RenderGLProbe, CameraTranslationXUploadsRowMajorViewProjection)
{
    Camera camera = MakeCamera();
    camera.SetView(Matrix4::Translate(Bamboo::Vector3{-16.0f, 0.0f, 0.0f}));
    ClearAndBegin(camera);
    const Matrix4 quad = Matrix4::Translate(Bamboo::Vector3{16.0f, 0.0f, 0.0f}) *
                         Matrix4::Scale(Bamboo::Vector3{8.0f, 8.0f, 1.0f});
    Renderer2D::DrawQuad(quad, Color(1.0f, 0.0f, 0.0f, 1.0f));
    Renderer2D::EndScene();
    glFinish();

    ExpectPixelNear(ReadPixel(kCenter, kCenter), 255, 0, 0, 255);
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
}

TEST_F(RenderGLProbe, CameraTranslationYUploadsRowMajorViewProjection)
{
    Camera camera = MakeCamera();
    camera.SetView(Matrix4::Translate(Bamboo::Vector3{0.0f, -12.0f, 0.0f}));
    ClearAndBegin(camera);
    const Matrix4 quad = Matrix4::Translate(Bamboo::Vector3{0.0f, 12.0f, 0.0f}) *
                         Matrix4::Scale(Bamboo::Vector3{8.0f, 8.0f, 1.0f});
    Renderer2D::DrawQuad(quad, Color(1.0f, 0.0f, 0.0f, 1.0f));
    Renderer2D::EndScene();
    glFinish();

    ExpectPixelNear(ReadPixel(kCenter, kCenter), 255, 0, 0, 255);
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
}

TEST_F(RenderGLProbe, CameraRotationMatchesCPUProjection)
{
    Camera camera = MakeCamera();
    camera.SetView(Matrix4::RotateZ(0.5f));
    const Bamboo::Vector3 worldCenter{16.0f, 0.0f, 0.0f};
    const Bamboo::Vector3 clip = camera.GetViewProjection() * worldCenter;
    const int expectedX = static_cast<int>(std::lround((clip.x * 0.5f + 0.5f) * kSize));
    const int expectedY = static_cast<int>(std::lround((clip.y * 0.5f + 0.5f) * kSize));
    ASSERT_GE(expectedX, 0);
    ASSERT_LT(expectedX, kSize);
    ASSERT_GE(expectedY, 0);
    ASSERT_LT(expectedY, kSize);
    ASSERT_NE(expectedX, kCenter);
    ASSERT_NE(expectedY, kCenter);

    ClearAndBegin(camera);
    const Matrix4 quad = Matrix4::Translate(worldCenter) *
                         Matrix4::Scale(Bamboo::Vector3{8.0f, 8.0f, 1.0f});
    Renderer2D::DrawQuad(quad, Color(1.0f, 0.0f, 0.0f, 1.0f));
    Renderer2D::EndScene();
    glFinish();

    ExpectPixelNear(ReadPixel(expectedX, expectedY), 255, 0, 0, 255);
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
}

TEST_F(RenderGLProbe, SolidSpriteSamplesTextureAndMultipliesColor)
{
    const Camera camera = MakeCamera();
    const Matrix4 fullViewport = Matrix4::Scale(Bamboo::Vector3{64.0f, 64.0f, 1.0f});
    ClearAndBegin(camera);
    Renderer2D::DrawSprite(fullViewport, Color(1.0f, 1.0f, 1.0f, 1.0f), MakeHandle(1));
    Renderer2D::EndScene();
    glFinish();
    ExpectPixelNear(ReadPixel(kCenter, kCenter), 255, 0, 0, 255);

    ClearAndBegin(camera);
    Renderer2D::DrawSprite(fullViewport, Color(1.0f, 1.0f, 0.5f, 1.0f), MakeHandle(2));
    Renderer2D::EndScene();
    glFinish();
    // 蓝纹理 (0,0,1) * 颜色 (1,1,0.5) = (0,0,0.5)。
    ExpectPixelNear(ReadPixel(kCenter, kCenter), 0, 0, 128, 255, 3);
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
}

TEST_F(RenderGLProbe, CustomUvSamplesAtlasRegion)
{
    const Camera camera = MakeCamera();
    const Matrix4 fullViewport = Matrix4::Scale(Bamboo::Vector3{64.0f, 64.0f, 1.0f});
    const std::array<Vector2, 4> leftUV = {
        Vector2{0.0f, 0.0f}, Vector2{0.5f, 0.0f}, Vector2{0.5f, 1.0f}, Vector2{0.0f, 1.0f},
    };
    const std::array<Vector2, 4> rightUV = {
        Vector2{0.5f, 0.0f}, Vector2{1.0f, 0.0f}, Vector2{1.0f, 1.0f}, Vector2{0.5f, 1.0f},
    };

    ClearAndBegin(camera);
    Renderer2D::DrawSprite(fullViewport, Color(1.0f, 1.0f, 1.0f, 1.0f), leftUV, MakeHandle(3));
    Renderer2D::EndScene();
    glFinish();
    ExpectPixelNear(ReadPixel(kCenter, kCenter), 255, 0, 0, 255);

    ClearAndBegin(camera);
    Renderer2D::DrawSprite(fullViewport, Color(1.0f, 1.0f, 1.0f, 1.0f), rightUV, MakeHandle(3));
    Renderer2D::EndScene();
    glFinish();
    ExpectPixelNear(ReadPixel(kCenter, kCenter), 0, 0, 255, 255);
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
}

TEST_F(RenderGLProbe, MixedQuadAndSpriteDrawOrderFollowsSubmission)
{
    const Camera camera = MakeCamera();
    ClearAndBegin(camera);
    const Matrix4 fullViewport = Matrix4::Scale(Bamboo::Vector3{64.0f, 64.0f, 1.0f});
    Renderer2D::DrawQuad(fullViewport, Color(1.0f, 0.0f, 0.0f, 1.0f));
    Renderer2D::DrawSprite(fullViewport, Color(1.0f, 1.0f, 1.0f, 1.0f), MakeHandle(2));
    Renderer2D::DrawQuad(fullViewport, Color(0.0f, 1.0f, 0.0f, 1.0f));
    Renderer2D::EndScene();
    glFinish();

    // 统一批次按提交顺序：最后提交的绿色 quad 必须在蓝色精灵之上。
    ExpectPixelNear(ReadPixel(kCenter, kCenter), 0, 255, 0, 255);
    const Renderer2D::Statistics stats = Renderer2D::GetStatistics();
    EXPECT_EQ(stats.DrawCalls, 1u);
    EXPECT_EQ(stats.Batches, 1u);
    EXPECT_EQ(stats.Quads, 2u);
    EXPECT_EQ(stats.Sprites, 1u);
    EXPECT_EQ(stats.TextureBindings, 2u); // 白槽 + 蓝纹理槽
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
}

TEST_F(RenderGLProbe, TwoHundredFiftySpritesUseThreeDrawCalls)
{
    const Camera camera = MakeCamera();
    ClearAndBegin(camera);
    const Matrix4 quad = Matrix4::Scale(Bamboo::Vector3{4.0f, 4.0f, 1.0f});
    for (uint32_t i = 0; i < 250; ++i)
    {
        Renderer2D::DrawSprite(quad, Color(1.0f, 1.0f, 1.0f, 1.0f), MakeHandle(1));
    }
    Renderer2D::EndScene();
    glFinish();

    const Renderer2D::Statistics stats = Renderer2D::GetStatistics();
    EXPECT_EQ(stats.DrawCalls, 3u);
    EXPECT_EQ(stats.Batches, 3u);
    EXPECT_EQ(stats.Sprites, 250u);
    EXPECT_EQ(stats.Quads, 0u);
    EXPECT_EQ(stats.Triangles, 0u);
    EXPECT_EQ(stats.TextureBindings, 6u); // 3 批 × (白槽 + 红纹理槽)
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
}

TEST_F(RenderGLProbe, ManyDistinctTexturesStartSecondBatchAndBindAllSlots)
{
    const Camera camera = MakeCamera();
    const Matrix4 fullViewport = Matrix4::Scale(Bamboo::Vector3{64.0f, 64.0f, 1.0f});
    ClearAndBegin(camera);
    for (uint32_t i = 0; i < 31; ++i)
    {
        Renderer2D::DrawSprite(fullViewport, Color(1.0f, 1.0f, 1.0f, 1.0f), MakeHandle(1000 + i));
    }
    // 第 32 张不同有效纹理：提交前换批，并在新批里拿到槽 1。
    Renderer2D::DrawSprite(fullViewport, Color(1.0f, 1.0f, 1.0f, 1.0f), MakeHandle(1031));
    Renderer2D::EndScene();
    glFinish();

    const uint8_t r = static_cast<uint8_t>(32 * 7);
    ExpectPixelNear(ReadPixel(kCenter, kCenter), r, 0, 255 - r, 255);
    const Renderer2D::Statistics stats = Renderer2D::GetStatistics();
    EXPECT_EQ(stats.DrawCalls, 2u);
    EXPECT_EQ(stats.Batches, 2u);
    EXPECT_EQ(stats.Sprites, 32u);
    EXPECT_EQ(stats.TextureBindings, 34u); // 32 槽 + 新批 2 槽
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
}

TEST_F(RenderGLProbe, TextureFallbackToWhiteWhenValidHandleReturnsNull)
{
    const Camera camera = MakeCamera();
    const Matrix4 fullViewport = Matrix4::Scale(Bamboo::Vector3{64.0f, 64.0f, 1.0f});
    s_Source->returnNullForValid = true;
    // 先让槽 1 上留有蓝色旧绑定，验证 Renderer 的显式白纹理回退不会沿用旧纹理。
    s_Source->blue->Bind(1);

    ClearAndBegin(camera);
    Renderer2D::DrawSprite(fullViewport, Color(1.0f, 1.0f, 1.0f, 1.0f), MakeHandle(1));
    Renderer2D::EndScene();
    glFinish();

    ExpectPixelNear(ReadPixel(kCenter, kCenter), 255, 255, 255, 255);
    EXPECT_EQ(Renderer2D::GetStatistics().TextureBindings, 2u); // 槽 0 + 槽 1 回退白纹理
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
}
