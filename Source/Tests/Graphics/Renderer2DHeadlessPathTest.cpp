#include <gtest/gtest.h>

#include "Graphics/Renderer2D.h"
#include "Math/Color.h"
#include "Math/Matrix4.h"
#include "Math/Vector2.h"
#include "Math/Vector3.h"

#include <array>
#include <cstdint>
#include <vector>

namespace
{
    const Bamboo::Matrix4 kIdentity{};
    const Bamboo::Color kColor(0.25f, 0.5f, 0.75f, 1.0f);
    const std::array<Bamboo::Vector2, 4> kCustomUV = {
        Bamboo::Vector2{0.0f, 0.0f},
        Bamboo::Vector2{0.5f, 0.0f},
        Bamboo::Vector2{0.5f, 0.5f},
        Bamboo::Vector2{0.0f, 0.5f},
    };

    Bamboo::AssetHandle MakeHandle(uint64_t id)
    {
        return Bamboo::AssetHandle(Bamboo::UUID(id));
    }

    void DrawQuadByOverload(int overload, float x)
    {
        switch (overload)
        {
        case 0:
            Bamboo::Renderer2D::DrawQuad(Bamboo::Vector2{x, 0.0f},
                                         Bamboo::Vector2{1.0f, 1.0f}, kColor);
            break;
        case 1:
            Bamboo::Renderer2D::DrawQuad(Bamboo::Vector3{x, 0.0f, 0.0f},
                                         Bamboo::Vector2{1.0f, 1.0f}, kColor);
            break;
        default:
            Bamboo::Renderer2D::DrawQuad(
                Bamboo::Matrix4::Translate(Bamboo::Vector3{x, 0.0f, 0.0f}), kColor);
            break;
        }
    }

    void DrawSpriteByOverload(int overload, const Bamboo::AssetHandle &handle)
    {
        if (overload == 0)
        {
            Bamboo::Renderer2D::DrawSprite(kIdentity, kColor, handle);
        }
        else
        {
            Bamboo::Renderer2D::DrawSprite(kIdentity, kColor, kCustomUV, handle);
        }
    }

    /// 通过生产入口 Draw*/BeginScene/EndScene 驱动 Renderer2D。
    /// InitHeadless 只分配 CPU 存储，Flush 只记录每个非空批次，不接触窗口或 GL。
    class Renderer2DHeadlessPathTest : public ::testing::Test
    {
    protected:
        std::vector<Bamboo::Renderer2D::BatchRecord> batches;

        void BeginRecording()
        {
            batches.clear();
            Bamboo::Renderer2D::InitHeadless(
                [this](const Bamboo::Renderer2D::BatchRecord &record)
                {
                    batches.push_back(record);
                });
            Bamboo::Renderer2D::BeginScene();
        }

        void EndRecording()
        {
            Bamboo::Renderer2D::EndScene();
            Bamboo::Renderer2D::Shutdown();
        }

        void TearDown() override
        {
            Bamboo::Renderer2D::Shutdown();
        }
    };
}

TEST_F(Renderer2DHeadlessPathTest, ThreeDrawQuadOverloadsSplitAtOneHundred)
{
    for (int overload = 0; overload < 3; ++overload)
    {
        SCOPED_TRACE(::testing::Message() << "DrawQuad overload " << overload);
        BeginRecording();
        for (uint32_t i = 0; i < 101; ++i)
        {
            DrawQuadByOverload(overload, static_cast<float>(i));
        }
        EndRecording();

        ASSERT_EQ(batches.size(), 2u);
        EXPECT_EQ(batches[0].QuadCount, 100u);
        EXPECT_EQ(batches[0].TriangleCount, 0u);
        EXPECT_EQ(batches[0].SpriteCount, 0u);
        EXPECT_EQ(batches[1].QuadCount, 1u);
        EXPECT_EQ(batches[0].QuadCount + batches[1].QuadCount, 101u);
    }
}

TEST_F(Renderer2DHeadlessPathTest, DrawTriangleSplitsAtOneHundred)
{
    BeginRecording();
    for (uint32_t i = 0; i < 101; ++i)
    {
        Bamboo::Renderer2D::DrawTriangle(
            Bamboo::Vector3{static_cast<float>(i), 0.0f, 0.0f}, kColor);
    }
    EndRecording();

    ASSERT_EQ(batches.size(), 2u);
    EXPECT_EQ(batches[0].TriangleCount, 100u);
    EXPECT_EQ(batches[0].QuadCount, 0u);
    EXPECT_EQ(batches[0].SpriteCount, 0u);
    EXPECT_EQ(batches[1].TriangleCount, 1u);
    EXPECT_EQ(batches[0].TriangleCount + batches[1].TriangleCount, 101u);
}

TEST_F(Renderer2DHeadlessPathTest, TwoDrawSpriteOverloadsSplitAtOneHundred)
{
    for (int overload = 0; overload < 2; ++overload)
    {
        for (int kind = 0; kind < 2; ++kind)
        {
            const Bamboo::AssetHandle handle =
                kind == 0 ? Bamboo::AssetHandle{} : MakeHandle(7);
            SCOPED_TRACE(::testing::Message()
                         << "DrawSprite overload " << overload
                         << ", handleValid=" << handle.IsValid());

            BeginRecording();
            for (uint32_t i = 0; i < 101; ++i)
            {
                DrawSpriteByOverload(overload, handle);
            }
            EndRecording();

            ASSERT_EQ(batches.size(), 2u);
            EXPECT_EQ(batches[0].SpriteCount, 100u);
            EXPECT_EQ(batches[1].SpriteCount, 1u);
            EXPECT_EQ(batches[0].SpriteCount + batches[1].SpriteCount, 101u);

            const uint32_t expectedSlots = handle.IsValid() ? 2u : 1u;
            const float expectedTexIndex = handle.IsValid() ? 1.0f : 0.0f;
            EXPECT_EQ(batches[0].SpriteSlotCount, expectedSlots);
            EXPECT_EQ(batches[1].SpriteSlotCount, expectedSlots);
            EXPECT_FLOAT_EQ(batches[0].LastSpriteTexIndex, expectedTexIndex);
            EXPECT_FLOAT_EQ(batches[1].LastSpriteTexIndex, expectedTexIndex);
            EXPECT_FALSE(batches[1].SpriteSlotHandles[0].IsValid());
            if (handle.IsValid())
            {
                EXPECT_EQ(batches[1].SpriteSlotHandles[1], handle);
            }
        }
    }
}

TEST_F(Renderer2DHeadlessPathTest, TwoDrawSpriteOverloadsStartNewBatchForThirtySecondTexture)
{
    for (int overload = 0; overload < 2; ++overload)
    {
        SCOPED_TRACE(::testing::Message() << "DrawSprite overload " << overload);
        BeginRecording();
        for (uint32_t i = 1; i <= 31; ++i)
        {
            DrawSpriteByOverload(overload, MakeHandle(i));
        }
        DrawSpriteByOverload(overload, MakeHandle(32));
        EndRecording();

        ASSERT_EQ(batches.size(), 2u);
        EXPECT_EQ(batches[0].SpriteCount, 31u);
        EXPECT_EQ(batches[0].SpriteSlotCount, 32u);
        EXPECT_FALSE(batches[0].SpriteSlotHandles[0].IsValid());
        for (uint32_t slot = 1; slot <= 31; ++slot)
        {
            EXPECT_EQ(batches[0].SpriteSlotHandles[slot], MakeHandle(slot));
        }
        EXPECT_EQ(batches[1].SpriteCount, 1u);
        EXPECT_EQ(batches[1].SpriteSlotCount, 2u);
        EXPECT_FALSE(batches[1].SpriteSlotHandles[0].IsValid());
        EXPECT_EQ(batches[1].SpriteSlotHandles[1], MakeHandle(32));
        EXPECT_FLOAT_EQ(batches[1].LastSpriteTexIndex, 1.0f);
        EXPECT_EQ(batches[0].SpriteCount + batches[1].SpriteCount, 32u);
    }
}

TEST_F(Renderer2DHeadlessPathTest, ExistingAndInvalidHandlesDoNotStartNewBatchWhenSlotsFull)
{
    for (int overload = 0; overload < 2; ++overload)
    {
        {
            SCOPED_TRACE(::testing::Message()
                         << "existing handles, slots full, DrawSprite overload " << overload);
            BeginRecording();
            for (uint32_t i = 1; i <= 31; ++i)
            {
                DrawSpriteByOverload(overload, MakeHandle(i));
            }
            DrawSpriteByOverload(overload, MakeHandle(1));
            DrawSpriteByOverload(overload, MakeHandle(31));
            EndRecording();

            ASSERT_EQ(batches.size(), 1u);
            EXPECT_EQ(batches[0].SpriteCount, 33u);
            EXPECT_EQ(batches[0].SpriteSlotCount, 32u);
            EXPECT_EQ(batches[0].SpriteSlotHandles[1], MakeHandle(1));
            EXPECT_EQ(batches[0].SpriteSlotHandles[31], MakeHandle(31));
            EXPECT_FLOAT_EQ(batches[0].LastSpriteTexIndex, 31.0f);
        }

        {
            SCOPED_TRACE(::testing::Message()
                         << "invalid handle, slots full, DrawSprite overload " << overload);
            BeginRecording();
            for (uint32_t i = 1; i <= 31; ++i)
            {
                DrawSpriteByOverload(overload, MakeHandle(i));
            }
            DrawSpriteByOverload(overload, Bamboo::AssetHandle{});
            EndRecording();

            ASSERT_EQ(batches.size(), 1u);
            EXPECT_EQ(batches[0].SpriteCount, 32u);
            EXPECT_EQ(batches[0].SpriteSlotCount, 32u);
            EXPECT_FALSE(batches[0].SpriteSlotHandles[0].IsValid());
            EXPECT_EQ(batches[0].SpriteSlotHandles[31], MakeHandle(31));
            EXPECT_FLOAT_EQ(batches[0].LastSpriteTexIndex, 0.0f);
        }
    }
}

TEST_F(Renderer2DHeadlessPathTest, MixedQuadsAndSpritesSharePrimitiveCapacity)
{
    const Bamboo::AssetHandle handle = MakeHandle(7);
    BeginRecording();
    for (uint32_t i = 0; i < 100; ++i)
    {
        if ((i % 2) == 0)
        {
            Bamboo::Renderer2D::DrawQuad(
                Bamboo::Matrix4::Translate(Bamboo::Vector3{static_cast<float>(i), 0.0f, 0.0f}),
                kColor);
        }
        else
        {
            Bamboo::Renderer2D::DrawSprite(kIdentity, kColor, handle);
        }
    }
    ASSERT_EQ(batches.size(), 0u);

    Bamboo::Renderer2D::DrawSprite(kIdentity, kColor, handle);
    EndRecording();

    ASSERT_EQ(batches.size(), 2u);
    EXPECT_EQ(batches[0].QuadCount, 50u);
    EXPECT_EQ(batches[0].SpriteCount, 50u);
    EXPECT_EQ(batches[0].SpriteSlotCount, 2u);
    EXPECT_EQ(batches[1].QuadCount, 0u);
    EXPECT_EQ(batches[1].SpriteCount, 1u);
    EXPECT_EQ(batches[1].SpriteSlotCount, 2u);
    EXPECT_EQ(batches[0].QuadCount + batches[0].SpriteCount, 100u);
}

TEST_F(Renderer2DHeadlessPathTest, MixedQuadsAndSpritesShareTextureSlots)
{
    BeginRecording();
    for (uint32_t i = 0; i < 10; ++i)
    {
        Bamboo::Renderer2D::DrawQuad(kIdentity, kColor);
    }
    for (uint32_t i = 1; i <= 31; ++i)
    {
        Bamboo::Renderer2D::DrawSprite(kIdentity, kColor, MakeHandle(i));
    }

    // 槽表已满时，四边形（无效句柄白槽）、已有句柄、无效句柄都不应换批。
    Bamboo::Renderer2D::DrawQuad(kIdentity, kColor);
    Bamboo::Renderer2D::DrawSprite(kIdentity, kColor, MakeHandle(1));
    Bamboo::Renderer2D::DrawSprite(kIdentity, kColor, Bamboo::AssetHandle{});
    ASSERT_EQ(batches.size(), 0u);

    // 第 32 张不同有效纹理在统一批次中换批。
    Bamboo::Renderer2D::DrawSprite(kIdentity, kColor, MakeHandle(32));
    EndRecording();

    ASSERT_EQ(batches.size(), 2u);
    EXPECT_EQ(batches[0].QuadCount, 11u);
    EXPECT_EQ(batches[0].SpriteCount, 33u);
    EXPECT_EQ(batches[0].SpriteSlotCount, 32u);
    EXPECT_EQ(batches[0].SpriteSlotHandles[1], MakeHandle(1));
    EXPECT_EQ(batches[0].SpriteSlotHandles[31], MakeHandle(31));
    EXPECT_EQ(batches[1].QuadCount, 0u);
    EXPECT_EQ(batches[1].SpriteCount, 1u);
    EXPECT_EQ(batches[1].SpriteSlotCount, 2u);
    EXPECT_EQ(batches[1].SpriteSlotHandles[1], MakeHandle(32));
    EXPECT_FLOAT_EQ(batches[1].LastSpriteTexIndex, 1.0f);
}

TEST_F(Renderer2DHeadlessPathTest, StatisticsAccumulateAcrossBatchesAndResetOnNewScene)
{
    BeginRecording();
    for (uint32_t i = 0; i < 250; ++i)
    {
        Bamboo::Renderer2D::DrawSprite(kIdentity, kColor, Bamboo::AssetHandle{});
    }
    Bamboo::Renderer2D::EndScene();

    Bamboo::Renderer2D::Statistics stats = Bamboo::Renderer2D::GetStatistics();
    EXPECT_EQ(stats.DrawCalls, 3u);
    EXPECT_EQ(stats.Batches, 3u);
    EXPECT_EQ(stats.Sprites, 250u);
    EXPECT_EQ(stats.Quads, 0u);
    EXPECT_EQ(stats.Triangles, 0u);
    EXPECT_EQ(stats.TextureBindings, 0u); // headless 不发真实 Bind
    EXPECT_EQ(Bamboo::Renderer2D::GetStatistics().DrawCalls, 3u); // EndScene 后仍可读

    Bamboo::Renderer2D::BeginScene();
    stats = Bamboo::Renderer2D::GetStatistics();
    EXPECT_EQ(stats.DrawCalls, 0u);
    EXPECT_EQ(stats.Batches, 0u);
    EXPECT_EQ(stats.Sprites, 0u);
    EXPECT_EQ(stats.Quads, 0u);
    EXPECT_EQ(stats.Triangles, 0u);
    EXPECT_EQ(stats.TextureBindings, 0u);

    Bamboo::Renderer2D::DrawQuad(kIdentity, kColor);
    Bamboo::Renderer2D::DrawTriangle(Bamboo::Vector3{0.0f, 0.0f, 0.0f}, kColor);
    Bamboo::Renderer2D::EndScene();
    stats = Bamboo::Renderer2D::GetStatistics();
    EXPECT_EQ(stats.DrawCalls, 2u); // 旧 triangle 路径一次 + 统一 sprite/quad 批次一次
    EXPECT_EQ(stats.Batches, 2u);
    EXPECT_EQ(stats.Quads, 1u);
    EXPECT_EQ(stats.Sprites, 0u);
    EXPECT_EQ(stats.Triangles, 1u);
    Bamboo::Renderer2D::Shutdown();
}
