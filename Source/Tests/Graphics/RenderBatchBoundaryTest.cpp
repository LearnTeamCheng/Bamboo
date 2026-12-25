#include <gtest/gtest.h>

#include "Core/Log.h"
#include "Math/Color.h"
#include "Math/Matrix4.h"
#include "Graphics/Batch/BatchState.h"
#include "Graphics/Batch/SpriteBatch.h"
#include "Graphics/Renderer2D.h"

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

    /// 断言失败会先写日志，日志器需要初始化；每个进程只初始化一次（死亡测试会在子进程中重新执行）。
    void EnsureLogInitialized()
    {
        static const bool initialized = []()
        {
            Bamboo::Log::Init();
            return true;
        }();
        (void)initialized;
    }

    Bamboo::AssetHandle MakeHandle(uint64_t id)
    {
        return Bamboo::AssetHandle(Bamboo::UUID(id));
    }

    /// 暴露基类 protected 的顶点分配入口，用来验证绕过上层检查时底层断言会停机。
    class ExposedSpriteBatch : public Bamboo::SpriteBatch
    {
    public:
        using Bamboo::SpriteBatch::AllocVertex;
        using Bamboo::SpriteBatch::Commit;
    };

    /// 在 CPU 上复现 Renderer2D::SubmitSprite 的判定：先问 NeedsNewBatchFor，
    /// 需要时结束当前批（这里用 BeginBatch 代替 NextBatch 的 Flush + StartBatch），再 Submit。
    struct SpriteBatchDriver
    {
        Bamboo::SpriteBatch &batch;
        const std::array<Bamboo::Vector2, 4> &uv;
        uint32_t batches{1};
        uint32_t lastCompletedPrimitiveCount{0};
        float lastCompletedTexIndex{0.0f};

        void Submit(const Bamboo::AssetHandle &handle)
        {
            if (batch.NeedsNewBatchFor(handle))
            {
                lastCompletedPrimitiveCount = batch.PrimitiveCount();
                if (batch.SubmittedVertexCount() > 0)
                {
                    lastCompletedTexIndex =
                        batch.SubmittedVertices()[batch.SubmittedVertexCount() - 1].texIndex;
                }
                ++batches;
                batch.BeginBatch();
            }
            batch.Submit(kIdentity, kColor, uv, handle);
        }
    };

    void RunSpriteOneHundred(const std::array<Bamboo::Vector2, 4> &uv,
                             const Bamboo::AssetHandle &handle, const char *label)
    {
        SCOPED_TRACE(label);
        Bamboo::SpriteBatch batch;
        batch.InitStorage(100);
        batch.BeginBatch();
        SpriteBatchDriver driver{batch, uv};

        for (uint32_t i = 0; i < 100; ++i)
        {
            ASSERT_FALSE(batch.NeedsNewBatchFor(handle));
            driver.Submit(handle);
        }

        EXPECT_EQ(driver.batches, 1u);
        EXPECT_EQ(batch.PrimitiveCount(), 100u);
        EXPECT_EQ(batch.SubmittedVertexCount(), 400u);
        EXPECT_TRUE(batch.IsFull());
    }

    void RunSpriteOneHundredAndOne(const std::array<Bamboo::Vector2, 4> &uv,
                                   const Bamboo::AssetHandle &handle,
                                   float expectedTexIndex, const char *label)
    {
        SCOPED_TRACE(label);
        Bamboo::SpriteBatch batch;
        batch.InitStorage(100);
        batch.BeginBatch();
        SpriteBatchDriver driver{batch, uv};

        for (uint32_t i = 0; i < 101; ++i)
        {
            driver.Submit(handle);
        }

        EXPECT_EQ(driver.batches, 2u);
        EXPECT_EQ(driver.lastCompletedPrimitiveCount, 100u);
        EXPECT_FLOAT_EQ(driver.lastCompletedTexIndex, expectedTexIndex);
        EXPECT_EQ(batch.PrimitiveCount(), 1u);
        EXPECT_EQ(batch.SubmittedVertexCount(), 4u);
        EXPECT_FLOAT_EQ(batch.SubmittedVertices()[0].texIndex, expectedTexIndex);
        EXPECT_FLOAT_EQ(batch.SubmittedVertices()[0].texCoord.x, uv[0].x);
        EXPECT_FLOAT_EQ(batch.SubmittedVertices()[0].texCoord.y, uv[0].y);
    }

    void RunSpriteTextureSlotBoundary(const std::array<Bamboo::Vector2, 4> &uv,
                                      const char *label)
    {
        SCOPED_TRACE(label);
        Bamboo::SpriteBatch batch;
        batch.InitStorage(100);
        batch.BeginBatch();
        SpriteBatchDriver driver{batch, uv};

        for (uint32_t i = 1; i <= 31; ++i)
        {
            ASSERT_FALSE(batch.NeedsNewBatchFor(MakeHandle(i)));
            driver.Submit(MakeHandle(i));
            ASSERT_EQ(driver.batches, 1u);
            EXPECT_EQ(batch.UsedSlotCount(), i + 1);
            EXPECT_EQ(batch.GetSlotHandle(i), MakeHandle(i));
        }
        ASSERT_EQ(batch.UsedSlotCount(), Bamboo::SpriteBatch::kMaxTextureSlots);
        ASSERT_TRUE(batch.IsTextureSlotsFull());
        ASSERT_EQ(batch.PrimitiveCount(), 31u);

        // 第 32 张不同的有效纹理：提交前必须换批，不能落回白槽。
        const Bamboo::AssetHandle handle32 = MakeHandle(32);
        EXPECT_TRUE(batch.NeedsNewBatchFor(handle32));
        driver.Submit(handle32);
        EXPECT_EQ(driver.batches, 2u);
        EXPECT_EQ(driver.lastCompletedPrimitiveCount, 31u);
        EXPECT_EQ(batch.PrimitiveCount(), 1u);
        EXPECT_EQ(batch.UsedSlotCount(), 2u);
        EXPECT_EQ(batch.GetSlotHandle(1), handle32);
        EXPECT_FALSE(batch.GetSlotHandle(0).IsValid());
        for (int i = 0; i < 4; ++i)
        {
            EXPECT_FLOAT_EQ(batch.SubmittedVertices()[i].texIndex, 1.0f);
            EXPECT_FLOAT_EQ(batch.SubmittedVertices()[i].texCoord.x, uv[i].x);
            EXPECT_FLOAT_EQ(batch.SubmittedVertices()[i].texCoord.y, uv[i].y);
        }
    }

    void RunSpriteFullSlotReuse(const std::array<Bamboo::Vector2, 4> &uv, const char *label)
    {
        SCOPED_TRACE(label);
        Bamboo::SpriteBatch batch;
        batch.InitStorage(100);
        batch.BeginBatch();
        SpriteBatchDriver driver{batch, uv};

        for (uint32_t i = 1; i <= 31; ++i)
        {
            driver.Submit(MakeHandle(i));
        }
        ASSERT_EQ(driver.batches, 1u);
        ASSERT_EQ(batch.UsedSlotCount(), 32u);
        ASSERT_TRUE(batch.IsTextureSlotsFull());

        // 槽表已满，但已有纹理复用槽 1，不需要换批。
        EXPECT_FALSE(batch.NeedsNewBatchFor(MakeHandle(1)));
        driver.Submit(MakeHandle(1));
        EXPECT_EQ(driver.batches, 1u);
        EXPECT_EQ(batch.UsedSlotCount(), 32u);
        EXPECT_EQ(batch.PrimitiveCount(), 32u);
        EXPECT_FLOAT_EQ(batch.SubmittedVertices()[31 * 4].texIndex, 1.0f);

        // 无效 handle 用槽 0（白纹理），槽表已满也不换批、不占新槽。
        EXPECT_FALSE(batch.NeedsNewBatchFor(Bamboo::AssetHandle{}));
        driver.Submit(Bamboo::AssetHandle{});
        EXPECT_EQ(driver.batches, 1u);
        EXPECT_EQ(batch.UsedSlotCount(), 32u);
        EXPECT_EQ(batch.PrimitiveCount(), 33u);
        EXPECT_FLOAT_EQ(batch.SubmittedVertices()[32 * 4].texIndex, 0.0f);
        EXPECT_FALSE(batch.GetSlotHandle(0).IsValid());

        // 另一个已有纹理复用原槽 31。
        EXPECT_FALSE(batch.NeedsNewBatchFor(MakeHandle(31)));
        driver.Submit(MakeHandle(31));
        EXPECT_EQ(driver.batches, 1u);
        EXPECT_EQ(batch.UsedSlotCount(), 32u);
        EXPECT_EQ(batch.PrimitiveCount(), 34u);
        EXPECT_FLOAT_EQ(batch.SubmittedVertices()[33 * 4].texIndex, 31.0f);
    }
}

TEST(RenderBatchAssertTest, FailedAssertLogsAndTerminatesProcess)
{
    EXPECT_DEATH(
        {
            EnsureLogInitialized();
            BAMBOO_ASSERT(false, "expected assertion failure");
        },
        "Assertion Failed");
}

TEST(PrimitiveBatchCounterTest, HundredPrimitivesFillOneBatch)
{
    Bamboo::PrimitiveBatchCounter counter;
    counter.BeginBatch();
    for (uint32_t i = 0; i < 100; ++i)
    {
        ASSERT_FALSE(counter.IsFull(100));
        counter.Commit(100);
    }
    EXPECT_EQ(counter.Count(), 100u);
    EXPECT_TRUE(counter.IsFull(100));
}

TEST(PrimitiveBatchCounterTest, HundredAndFirstPrimitiveStartsSecondBatch)
{
    Bamboo::PrimitiveBatchCounter counter;
    counter.BeginBatch();
    uint32_t batches = 1;
    uint32_t firstBatchCount = 0;
    for (uint32_t i = 0; i < 101; ++i)
    {
        if (counter.IsFull(100))
        {
            firstBatchCount = counter.Count();
            ++batches;
            counter.BeginBatch();
        }
        ASSERT_FALSE(counter.IsFull(100));
        counter.Commit(100);
    }
    EXPECT_EQ(batches, 2u);
    EXPECT_EQ(firstBatchCount, 100u);
    EXPECT_EQ(counter.Count(), 1u);
}

TEST(PrimitiveBatchCounterTest, CommitPastCapacityTerminates)
{
    EXPECT_DEATH(
        {
            EnsureLogInitialized();
            Bamboo::PrimitiveBatchCounter counter;
            counter.BeginBatch();
            for (uint32_t i = 0; i < 100; ++i)
            {
                counter.Commit(100);
            }
            counter.Commit(100);
        },
        "capacity exceeded");
}

// 旧裸数组三角形路径（Renderer2DData::TriangleCounter）与 PrimitiveBatch 都用
// PrimitiveBatchCounter，容量同为 100；这里直接驱动同一状态机。
TEST(LegacyTriangleBoundaryTest, HundredTrianglesFillOneBatch)
{
    Bamboo::PrimitiveBatchCounter counter;
    counter.BeginBatch();
    for (uint32_t i = 0; i < 100; ++i)
    {
        ASSERT_FALSE(counter.IsFull(100));
        counter.Commit(100);
    }
    EXPECT_EQ(counter.Count(), 100u);
    EXPECT_TRUE(counter.IsFull(100));
}

TEST(LegacyTriangleBoundaryTest, HundredAndFirstTriangleStartsSecondBatch)
{
    Bamboo::PrimitiveBatchCounter counter;
    counter.BeginBatch();
    uint32_t batches = 1;
    uint32_t firstBatchCount = 0;
    for (uint32_t i = 0; i < 101; ++i)
    {
        if (counter.IsFull(100))
        {
            firstBatchCount = counter.Count();
            ++batches;
            counter.BeginBatch();
        }
        ASSERT_FALSE(counter.IsFull(100));
        counter.Commit(100);
    }
    EXPECT_EQ(batches, 2u);
    EXPECT_EQ(firstBatchCount, 100u);
    EXPECT_EQ(counter.Count(), 1u);
}

TEST(UnifiedBatchBoundaryTest, HundredQuadsFillOneBatch)
{
    Bamboo::SpriteBatch batch;
    batch.InitStorage(100);
    batch.BeginBatch();
    for (uint32_t i = 0; i < 100; ++i)
    {
        ASSERT_FALSE(batch.IsFull());
        // DrawQuad 的统一提交：无效句柄落白槽 + 整张图 UV。
        batch.Submit(kIdentity, kColor, Bamboo::SpriteBatch::kFullUV, Bamboo::AssetHandle{});
    }
    EXPECT_EQ(batch.PrimitiveCount(), 100u);
    EXPECT_EQ(batch.SubmittedVertexCount(), 400u);
    EXPECT_TRUE(batch.IsFull());
    EXPECT_FALSE(batch.IsEmpty());
    EXPECT_EQ(batch.UsedSlotCount(), 1u);
}

TEST(UnifiedBatchBoundaryTest, HundredAndFirstQuadStartsSecondBatch)
{
    std::vector<Bamboo::Renderer2D::BatchRecord> batches;
    Bamboo::Renderer2D::InitHeadless(
        [&batches](const Bamboo::Renderer2D::BatchRecord &record)
        {
            batches.push_back(record);
        });
    Bamboo::Renderer2D::BeginScene();
    for (uint32_t i = 0; i < 101; ++i)
    {
        Bamboo::Renderer2D::DrawQuad(
            Bamboo::Matrix4::Translate(Bamboo::Vector3{static_cast<float>(i), 0.0f, 0.0f}),
            kColor);
    }
    Bamboo::Renderer2D::EndScene();
    Bamboo::Renderer2D::Shutdown();

    ASSERT_EQ(batches.size(), 2u);
    EXPECT_EQ(batches[0].QuadCount, 100u);
    EXPECT_EQ(batches[0].SpriteCount, 0u);
    EXPECT_EQ(batches[1].QuadCount, 1u);
    EXPECT_EQ(batches[0].QuadCount + batches[1].QuadCount, 101u);
}

TEST(UnifiedBatchBoundaryTest, PreservesSubmissionOrderWithinCapacity)
{
    Bamboo::SpriteBatch batch;
    batch.InitStorage(100);
    batch.BeginBatch();
    batch.Submit(kIdentity, Bamboo::Color(1.0f, 0.0f, 0.0f, 1.0f),
                 Bamboo::SpriteBatch::kFullUV, Bamboo::AssetHandle{});
    batch.Submit(Bamboo::Matrix4::Translate(Bamboo::Vector3{10.0f, 0.0f, 0.0f}),
                 Bamboo::Color(0.0f, 1.0f, 0.0f, 1.0f),
                 Bamboo::SpriteBatch::kFullUV, Bamboo::AssetHandle{});
    ASSERT_EQ(batch.SubmittedVertexCount(), 8u);
    const Bamboo::SpriteVertexLayout *vertices = batch.SubmittedVertices();
    ASSERT_NE(vertices, nullptr);
    EXPECT_FLOAT_EQ(vertices[0].position.x, -0.5f);
    EXPECT_FLOAT_EQ(vertices[1].position.x, 0.5f);
    EXPECT_FLOAT_EQ(vertices[0].color.g, 0.0f);
    EXPECT_FLOAT_EQ(vertices[4].position.x, 9.5f);
    EXPECT_FLOAT_EQ(vertices[5].position.x, 10.5f);
    EXPECT_FLOAT_EQ(vertices[4].color.g, 1.0f);
    EXPECT_FLOAT_EQ(vertices[0].texIndex, 0.0f);
    EXPECT_FLOAT_EQ(vertices[4].texIndex, 0.0f);
}

TEST(UnifiedBatchBoundaryTest, MixedQuadAndSpriteSubmissionOrderIsPreserved)
{
    Bamboo::SpriteBatch batch;
    batch.InitStorage(100);
    batch.BeginBatch();
    const auto handle = MakeHandle(7);
    batch.Submit(kIdentity, Bamboo::Color(1.0f, 0.0f, 0.0f, 1.0f),
                 Bamboo::SpriteBatch::kFullUV, Bamboo::AssetHandle{});
    batch.Submit(kIdentity, Bamboo::Color(0.0f, 1.0f, 0.0f, 1.0f),
                 Bamboo::SpriteBatch::kFullUV, handle);
    batch.Submit(Bamboo::Matrix4::Translate(Bamboo::Vector3{10.0f, 0.0f, 0.0f}),
                 Bamboo::Color(0.0f, 0.0f, 1.0f, 1.0f),
                 Bamboo::SpriteBatch::kFullUV, Bamboo::AssetHandle{});
    ASSERT_EQ(batch.SubmittedVertexCount(), 12u);
    const Bamboo::SpriteVertexLayout *vertices = batch.SubmittedVertices();
    ASSERT_NE(vertices, nullptr);
    EXPECT_FLOAT_EQ(vertices[0].color.r, 1.0f);
    EXPECT_FLOAT_EQ(vertices[0].texIndex, 0.0f);
    EXPECT_FLOAT_EQ(vertices[4].color.g, 1.0f);
    EXPECT_FLOAT_EQ(vertices[4].texIndex, 1.0f);
    EXPECT_FLOAT_EQ(vertices[8].color.b, 1.0f);
    EXPECT_FLOAT_EQ(vertices[8].texIndex, 0.0f);
    EXPECT_FLOAT_EQ(vertices[8].position.x, 9.5f);
    EXPECT_EQ(batch.PrimitiveCount(), 3u);
    EXPECT_EQ(batch.UsedSlotCount(), 2u);
}

TEST(UnifiedBatchBoundaryTest, DefensiveSubmitAbortsWhenFull)
{
    EXPECT_DEATH(
        {
            EnsureLogInitialized();
            Bamboo::SpriteBatch batch;
            batch.InitStorage(100);
            batch.BeginBatch();
            for (uint32_t i = 0; i < 100; ++i)
            {
                batch.Submit(kIdentity, kColor, Bamboo::SpriteBatch::kFullUV, Bamboo::AssetHandle{});
            }
            batch.Submit(kIdentity, kColor, Bamboo::SpriteBatch::kFullUV, Bamboo::AssetHandle{});
        },
        "SpriteBatch is full");
}

TEST(UnifiedBatchBoundaryTest, DefensiveAllocateAbortsWhenFull)
{
    EXPECT_DEATH(
        {
            EnsureLogInitialized();
            ExposedSpriteBatch batch;
            batch.InitStorage(100);
            batch.BeginBatch();
            for (uint32_t i = 0; i < 100; ++i)
            {
                batch.Submit(kIdentity, kColor, Bamboo::SpriteBatch::kFullUV, Bamboo::AssetHandle{});
            }
            (void)batch.AllocVertex();
        },
        "PrimitiveBatch is full");
}

TEST(UnifiedBatchBoundaryTest, DefensiveCommitAbortsWhenFull)
{
    EXPECT_DEATH(
        {
            EnsureLogInitialized();
            ExposedSpriteBatch batch;
            batch.InitStorage(100);
            batch.BeginBatch();
            for (uint32_t i = 0; i < 100; ++i)
            {
                batch.Submit(kIdentity, kColor, Bamboo::SpriteBatch::kFullUV, Bamboo::AssetHandle{});
            }
            batch.Commit();
        },
        "PrimitiveBatch::Commit called while full");
}

TEST(Renderer2DContractTest, InitWithoutTextureSourceAborts)
{
    EXPECT_DEATH(
        {
            EnsureLogInitialized();
            Bamboo::Renderer2D::Init(nullptr);
        },
        "non-null ITextureSource");
}

TEST(SpriteBatchBoundaryTest, HundredSpritesStayInOneBatchForBothOverloads)
{
    RunSpriteOneHundred(Bamboo::SpriteBatch::kFullUV, Bamboo::AssetHandle{}, "full uv / white");
    RunSpriteOneHundred(Bamboo::SpriteBatch::kFullUV, MakeHandle(7), "full uv / texture 7");
    RunSpriteOneHundred(kCustomUV, Bamboo::AssetHandle{}, "custom uv / white");
    RunSpriteOneHundred(kCustomUV, MakeHandle(7), "custom uv / texture 7");
}

TEST(SpriteBatchBoundaryTest, HundredAndFirstSpriteStartsSecondBatchForBothOverloads)
{
    RunSpriteOneHundredAndOne(Bamboo::SpriteBatch::kFullUV, Bamboo::AssetHandle{}, 0.0f,
                              "full uv / white");
    RunSpriteOneHundredAndOne(Bamboo::SpriteBatch::kFullUV, MakeHandle(7), 1.0f,
                              "full uv / texture 7");
    RunSpriteOneHundredAndOne(kCustomUV, Bamboo::AssetHandle{}, 0.0f, "custom uv / white");
    RunSpriteOneHundredAndOne(kCustomUV, MakeHandle(7), 1.0f, "custom uv / texture 7");
}

TEST(SpriteBatchBoundaryTest, DefensiveSubmitAbortsWhenPrimitiveCapacityExhausted)
{
    EXPECT_DEATH(
        {
            EnsureLogInitialized();
            Bamboo::SpriteBatch batch;
            batch.InitStorage(100);
            batch.BeginBatch();
            const Bamboo::AssetHandle handle = MakeHandle(1);
            for (uint32_t i = 0; i < 100; ++i)
            {
                batch.Submit(kIdentity, kColor, Bamboo::SpriteBatch::kFullUV, handle);
            }
            batch.Submit(kIdentity, kColor, Bamboo::SpriteBatch::kFullUV, handle);
        },
        "SpriteBatch is full");
}

TEST(SpriteBatchBoundaryTest, DefensiveSubmitAbortsWhenTextureSlotsExhaustedByNewHandle)
{
    EXPECT_DEATH(
        {
            EnsureLogInitialized();
            Bamboo::SpriteBatch batch;
            batch.InitStorage(100);
            batch.BeginBatch();
            for (uint32_t i = 1; i <= 31; ++i)
            {
                batch.Submit(kIdentity, kColor, Bamboo::SpriteBatch::kFullUV, MakeHandle(i));
            }
            batch.Submit(kIdentity, kColor, Bamboo::SpriteBatch::kFullUV, MakeHandle(32));
        },
        "texture slots are full");
}

TEST(SpriteBatchTextureSlotTest, ThirtyTwoDistinctTexturesStartSecondBatchForBothOverloads)
{
    RunSpriteTextureSlotBoundary(Bamboo::SpriteBatch::kFullUV, "full uv");
    RunSpriteTextureSlotBoundary(kCustomUV, "custom uv");
}

TEST(SpriteBatchTextureSlotTest, ExistingAndInvalidHandlesDoNotStartBatchWhenSlotsFull)
{
    RunSpriteFullSlotReuse(Bamboo::SpriteBatch::kFullUV, "full uv");
    RunSpriteFullSlotReuse(kCustomUV, "custom uv");
}
