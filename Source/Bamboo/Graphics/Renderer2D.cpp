#include "Renderer2D.h"

#include "../Bamboo/Core/Assert.h"
#include "../Bamboo/Graphics/Shader.h"
#include "../Bamboo/Graphics/Texture.h"
#include "../Bamboo/Graphics/VertexArray.h"
#include "../Bamboo/Graphics/RendererCommand.h"
#include "../Bamboo/Math/Matrix3.h"
#include "../Bamboo/Math/Matrix4.h"

#include "../Bamboo/Graphics/Camera.h"
#include "../Bamboo/Graphics/UniformBuffer.h"
#include "MatrixUpload.h"

#include "Batch/SpriteBatch.h"

#include <array>
#include <utility>

namespace Bamboo
{
    struct TriangleVertex
    {
        Vector3 position;
        Color color;
    };

    struct Renderer2DData
    {
        static const uint32_t MaxTriangles = 100;
        /// 四边形与精灵共用的单批图元上限。
        static const uint32_t MaxBatchPrimitives = 100;

        Ref<VertexArray> TriangleVertexArray;
        Ref<VertexBuffer> TriangleBuffer;
        Ref<Shader> TriangleShader;
        Vector3 TriangleVertexPositions[3];
        TriangleVertex *TriangleVertices = nullptr;
        TriangleVertex *TriangleVerticesPtr = nullptr;
        uint32_t TriangleIndexCount = 0;
        /// 旧裸数组三角形路径的容量计数（与 TriangleIndexCount 同步，供 100/101 边界判定）
        PrimitiveBatchCounter TriangleCounter;

        /// 带纹理四边形/精灵共用的批次；纯色四边形以无效句柄 + 白色槽 0 提交。
        SpriteBatch spriteBatch;
        /// 当前批内按提交入口区分的逻辑数量；实际共用同一顶点缓冲和一次 draw。
        uint32_t BatchQuads{0};
        uint32_t BatchSprites{0};

        /// 纹理来源（由 AssetManager 实现，Application 注入；普通 Init 必须非空）。
        /// 渲染器不持有纹理对象，只在 Flush 时借用 Texture* 调 Bind。
        ITextureSource *TextureSource{nullptr};

        struct CameraData
        {
            Matrix4 ViewProjectionMatrix;
        };

        Ref<UniformBuffer> CameraUniformBuffer;

        Renderer2D::Statistics Stats;

        /// 无窗口/GL 测试模式：Flush 只记录批次快照，不提交 GPU。
        bool Headless{false};
        Renderer2D::BatchObserver OnBatchFlushed;
    };

    static_assert(Renderer2D::RecordedTextureSlotCount == SpriteBatch::kMaxTextureSlots,
                  "BatchRecord 的槽表长度必须与 SpriteBatch 的纹理槽数量一致");

    static Renderer2DData s_Data;

    void Renderer2D::Init(ITextureSource *textureSource)
    {
        BAMBOO_ASSERT(textureSource != nullptr,
                      "Renderer2D::Init requires a non-null ITextureSource");
        s_Data.TextureSource = textureSource;
        s_Data.Headless = false;
        s_Data.OnBatchFlushed = nullptr;
        s_Data.Stats = {};

        // Triangle
        {
            s_Data.TriangleVertexArray = VertexArray::Create();
            s_Data.TriangleBuffer = VertexBuffer::Create(sizeof(TriangleVertex) * s_Data.MaxTriangles);

            s_Data.TriangleBuffer->SetLayout({
                {ShaderDatatType::Float3, "a_WorldPosition"},
                {ShaderDatatType::Float4, "a_Color"},
            });

            s_Data.TriangleVertices = new TriangleVertex[3 * s_Data.MaxTriangles];

            uint32_t *trianglesIndices = new uint32_t[3 * s_Data.MaxTriangles];
            for (uint32_t i = 0; i < s_Data.MaxTriangles; i++)
            {
                trianglesIndices[i * 3 + 0] = i * 3 + 0;
                trianglesIndices[i * 3 + 1] = i * 3 + 1;
                trianglesIndices[i * 3 + 2] = i * 3 + 2;
            }

            Ref<IndexBuffer> indexBuffer = IndexBuffer::Create(trianglesIndices, s_Data.MaxTriangles * 3);
            s_Data.TriangleVertexArray->SetIndexBuffer(indexBuffer);

            s_Data.TriangleShader = Shader::Create("triangle", "BambooAssets/Shaders/triangle.vert", "BambooAssets/Shaders/triangle.frag");

            s_Data.TriangleVertexArray->AddVertexBuffer(s_Data.TriangleBuffer);

            s_Data.TriangleVertexPositions[0] = {-0.5, -0.5, 0.0};
            s_Data.TriangleVertexPositions[1] = {0.5, -0.5, 0.0};
            s_Data.TriangleVertexPositions[2] = {0.0, 0.5, 0.0};

            delete[] trianglesIndices;
        }

        // SpriteBatch 同时承载纯色四边形与带纹理精灵。
        s_Data.CameraUniformBuffer = UniformBuffer::Create(sizeof(Renderer2DData::CameraData), 0);
        s_Data.spriteBatch.Init(s_Data.MaxBatchPrimitives);
        s_Data.spriteBatch.BeginBatch();
        s_Data.BatchQuads = 0;
        s_Data.BatchSprites = 0;
    }

    void Renderer2D::InitHeadless(BatchObserver observer)
    {
        // 允许在同一个测试进程里反复初始化：先释放上一次的 CPU 存储/状态。
        Shutdown();

        s_Data.Headless = true;
        s_Data.OnBatchFlushed = std::move(observer);
        s_Data.TextureSource = nullptr;

        // 与 Init 的三角形 CPU 路径一致，但不创建 VAO/VBO/Shader。
        s_Data.TriangleVertexPositions[0] = {-0.5f, -0.5f, 0.0f};
        s_Data.TriangleVertexPositions[1] = {0.5f, -0.5f, 0.0f};
        s_Data.TriangleVertexPositions[2] = {0.0f, 0.5f, 0.0f};
        s_Data.TriangleVertices = new TriangleVertex[3 * s_Data.MaxTriangles];
        s_Data.TriangleVerticesPtr = s_Data.TriangleVertices;
        s_Data.TriangleIndexCount = 0;
        s_Data.TriangleCounter.BeginBatch();

        // 四边形与精灵共用同一 CPU 顶点缓冲。
        s_Data.spriteBatch.InitStorage(s_Data.MaxBatchPrimitives);
        s_Data.spriteBatch.BeginBatch();
        s_Data.BatchQuads = 0;
        s_Data.BatchSprites = 0;

        s_Data.Stats = {};
    }

    void Renderer2D::BeginScene()
    {
        s_Data.Stats = {};
        StartBatch();
    }

    void Renderer2D::BeginScene(const Camera &camera)
    {
        // CPU Matrix4 是 row-major；GL/GLSL 按 column-major 读取原始 float[16]。
        // 在 GPU 上传边界统一转置，保持 CPU 侧数学约定不变。
        Matrix4 viewProjection = TransposeForGLUpload(camera.GetViewProjection());
        s_Data.CameraUniformBuffer->SetData(&viewProjection, sizeof(Renderer2DData::CameraData));
        s_Data.Stats = {};
        StartBatch();
    }

    void Renderer2D::EndScene()
    {
        Flush();
    }

    Renderer2D::Statistics Renderer2D::GetStatistics()
    {
        return s_Data.Stats;
    }

    void Renderer2D::StartBatch()
    {
        s_Data.TriangleIndexCount = 0;
        s_Data.TriangleVerticesPtr = s_Data.TriangleVertices;
        s_Data.TriangleCounter.BeginBatch();

        s_Data.spriteBatch.BeginBatch();
        s_Data.BatchQuads = 0;
        s_Data.BatchSprites = 0;
    }

    void Renderer2D::NextBatch()
    {
        Flush();
        StartBatch();
    }

    void Renderer2D::Flush()
    {
        if (s_Data.Headless)
        {
            BatchRecord record;
            const uint32_t triangleCount = s_Data.TriangleCounter.Count();
            const bool hasSpriteBatch = !s_Data.spriteBatch.IsEmpty();
            record.TriangleCount = triangleCount;
            record.QuadCount = s_Data.BatchQuads;
            record.SpriteCount = s_Data.BatchSprites;
            if (hasSpriteBatch)
            {
                record.SpriteSlotCount = s_Data.spriteBatch.UsedSlotCount();
                for (uint32_t slot = 0; slot < record.SpriteSlotCount; ++slot)
                {
                    record.SpriteSlotHandles[slot] = s_Data.spriteBatch.GetSlotHandle(slot);
                }
                const auto *vertices = s_Data.spriteBatch.SubmittedVertices();
                record.LastSpriteTexIndex =
                    vertices[s_Data.spriteBatch.SubmittedVertexCount() - 1].texIndex;
            }
            if (triangleCount > 0 || hasSpriteBatch)
            {
                // 无 GL draw；按实际会提交的非空批次记录计划中的 draw 次数供测试/统计。
                if (triangleCount > 0)
                {
                    ++s_Data.Stats.DrawCalls;
                    ++s_Data.Stats.Batches;
                }
                if (hasSpriteBatch)
                {
                    ++s_Data.Stats.DrawCalls;
                    ++s_Data.Stats.Batches;
                }
                if (s_Data.OnBatchFlushed)
                {
                    s_Data.OnBatchFlushed(record);
                }
            }
            return;
        }

        if (s_Data.TriangleIndexCount > 0)
        {
            uint32_t dataSize = std::distance(s_Data.TriangleVertices, s_Data.TriangleVerticesPtr) *
                                sizeof(*s_Data.TriangleVertices);

            s_Data.TriangleBuffer->SetData(s_Data.TriangleVertices, dataSize);

            s_Data.TriangleVertexArray->Bind();
            s_Data.TriangleShader->Bind();

            RendererCommand::DrawIndexed(s_Data.TriangleVertexArray, s_Data.TriangleIndexCount);

            ++s_Data.Stats.DrawCalls;
            ++s_Data.Stats.Batches;
        }

        if (!s_Data.spriteBatch.IsEmpty())
        {
            BAMBOO_ASSERT(s_Data.TextureSource != nullptr,
                          "Renderer2D::Flush requires an ITextureSource");
            Texture *whiteFallback = nullptr;
            for (uint32_t slot = 0; slot < s_Data.spriteBatch.UsedSlotCount(); ++slot)
            {
                Texture *texture =
                    s_Data.TextureSource->GetTexture(s_Data.spriteBatch.GetSlotHandle(slot));
                if (texture == nullptr)
                {
                    // 来源对缺失纹理返回 nullptr 时，不能沿用该槽的旧绑定；统一回退白纹理。
                    if (whiteFallback == nullptr)
                    {
                        whiteFallback = s_Data.TextureSource->GetTexture(AssetHandle{});
                    }
                    texture = whiteFallback;
                }
                BAMBOO_ASSERT(texture != nullptr,
                              "ITextureSource must provide a white texture for missing handles");
                if (texture != nullptr)
                {
                    texture->Bind(slot);
                    ++s_Data.Stats.TextureBindings;
                }
            }

            if (s_Data.spriteBatch.Flush())
            {
                ++s_Data.Stats.DrawCalls;
                ++s_Data.Stats.Batches;
            }
        }
    }

    void Renderer2D::DrawTriangle(const Vector3 &position, const Color &color)
    {
        // 旧裸数组三角形路径：当前固定缩放在原点附近，忽略传入 position（本次不改几何）。
        (void)position;
        float scale = 0.5f;
        Matrix3 m3 = Matrix3::Scale(scale, scale, scale);

        if (s_Data.TriangleCounter.IsFull(s_Data.MaxTriangles))
        {
            NextBatch();
        }
        BAMBOO_ASSERT(!s_Data.TriangleCounter.IsFull(s_Data.MaxTriangles),
                      "Triangle batch is full —— Renderer2D::DrawTriangle 应在提交前换批");
        BAMBOO_ASSERT(s_Data.TriangleVertices != nullptr &&
                          s_Data.TriangleVerticesPtr ==
                              s_Data.TriangleVertices + s_Data.TriangleCounter.Count() * 3,
                      "Triangle vertex storage is not initialized or cursor is out of sync");

        for (int i = 0; i < 3; i++)
        {
            s_Data.TriangleVerticesPtr->position = m3 * s_Data.TriangleVertexPositions[i];
            s_Data.TriangleVerticesPtr->color = color;
            s_Data.TriangleVerticesPtr++;
        }
        s_Data.TriangleIndexCount += 3;
        s_Data.TriangleCounter.Commit(s_Data.MaxTriangles);
        ++s_Data.Stats.Triangles;
    }

    void Renderer2D::DrawQuad(const Vector2 &position, const Vector2 &size, const Color &color)
    {
        // 顺序必须是"先缩放、后平移"：Translate(p) * Scale(s) 作用在原点得到 p。
        Matrix4 localMatrix = Matrix4::Translate(Vector3(position.x, position.y, 0.0f)) *
                              Matrix4::Scale(Vector3(size.x, size.y, 1.0f));
        SubmitQuad(localMatrix, color);
    }

    void Renderer2D::DrawQuad(const Vector3 &position, const Vector2 &size, const Color &color)
    {
        Matrix4 localMatrix = Matrix4::Translate(position) *
                              Matrix4::Scale(Vector3(size.x, size.y, 1.0f));
        SubmitQuad(localMatrix, color);
    }

    void Renderer2D::DrawQuad(const Matrix4 &localMatrix, const Color &color)
    {
        SubmitQuad(localMatrix, color);
    }

    void Renderer2D::SubmitQuad(const Matrix4 &localMatrix, const Color &color)
    {
        // 三个 DrawQuad 重载共用：与 DrawSprite 共享 100 图元上限。
        if (s_Data.spriteBatch.IsFull())
        {
            NextBatch();
        }
        s_Data.spriteBatch.Submit(localMatrix, color, SpriteBatch::kFullUV, AssetHandle{});
        ++s_Data.BatchQuads;
        ++s_Data.Stats.Quads;
    }

    /// 渲染层不认识 AssetManager，也不需要认识：句柄只是它转交给 ITextureSource 的键，
    /// 真正的解析（含 GPU 上传与 memoize）在资源层完成。
    void Renderer2D::DrawSprite(const Matrix4 &localMatrix, const Color &color, AssetHandle handle)
    {
        SubmitSprite(localMatrix, color, SpriteBatch::kFullUV, handle);
    }

    void Renderer2D::DrawSprite(const Matrix4 &localMatrix, const Color &color,
                                const std::array<Vector2, 4> &uv, AssetHandle handle)
    {
        SubmitSprite(localMatrix, color, uv, handle);
    }

    void Renderer2D::SubmitSprite(const Matrix4 &localMatrix, const Color &color,
                                  const std::array<Vector2, 4> &uv, AssetHandle handle)
    {
        // 两个 DrawSprite 重载共用：图元容量满，或有效新 handle 需要新纹理槽且槽已满时，
        // 都在写入前结束当前批；已有槽的 handle 与无效 handle（白槽）不会因槽满误换批。
        if (s_Data.spriteBatch.NeedsNewBatchFor(handle))
        {
            NextBatch();
        }

        s_Data.spriteBatch.Submit(localMatrix, color, uv, handle);
        ++s_Data.BatchSprites;
        ++s_Data.Stats.Sprites;
    }

    void Renderer2D::Shutdown()
    {
        delete[] s_Data.TriangleVertices;
        s_Data.TriangleVertices = nullptr;
        s_Data.TriangleVerticesPtr = nullptr;

        // 上下文仍存活时释放 GPU 引用；不能留到静态 s_Data 析构（那时窗口/上下文可能已销毁）。
        s_Data.TriangleVertexArray = nullptr;
        s_Data.TriangleBuffer = nullptr;
        s_Data.TriangleShader = nullptr;
        s_Data.CameraUniformBuffer = nullptr;

        s_Data.spriteBatch.ShutDown();
        s_Data.TriangleIndexCount = 0;
        s_Data.TriangleCounter.BeginBatch();
        s_Data.BatchQuads = 0;
        s_Data.BatchSprites = 0;
        s_Data.Stats = {};
        // 纹理对象不归渲染器所有，这里只断开来源，不释放
        s_Data.TextureSource = nullptr;
        s_Data.OnBatchFlushed = nullptr;
        s_Data.Headless = false;
    }
}
