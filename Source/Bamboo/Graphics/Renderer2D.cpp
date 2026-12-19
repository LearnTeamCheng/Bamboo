

#include "Renderer2D.h"

#include "../Bamboo/Core/Assert.h"
#include "../Bamboo/Graphics/Shader.h"
#include "../Bamboo/Graphics/VertexArray.h"
#include "../Bamboo/Graphics/RendererCommand.h"
#include "../Bamboo/Math/Matrix3.h"
#include "../Bamboo/Math/Matrix4.h"

#include "../Bamboo/Graphics/Camera.h"
#include "../Bamboo/Graphics/UniformBuffer.h"

#include "Batch/TriangleBatch.h"
#include "Batch/QuadBatch.h"
#include "Batch/SpriteBatch.h"
#include "../Bamboo/Game/Application.h"

#include <array>
#include <utility>

namespace Bamboo
{
    // /**三角形顶点 */
    struct TriangleVertex
    {
        Vector3 position;
        Color color;
    };

    /**矩形顶点 */
    struct QuadVertex
    {
        Vector3 position;
        Color color;
    };

    /**精灵顶点数据结构 */
    struct SpriteVertex
    {
        Vector3 Position;
        Color Color;
        // 纹理坐标
        Vector2 TexCoord;
        float TexIndex;
    };

    /**圆的顶点 */
    struct CircleVertex
    {
        Vector3 Position;
        Color Color;
        float Radius;
    };

    struct Renderer2DData
    {
        /// 最大三角形数量
        static const uint32_t MaxTriangles = 100;
        /// 最大顶点数量
        static const uint32_t MaxVertices = MaxTriangles * 3;
        /// 最大索引数量
        static const uint32_t MaxIndices = MaxVertices * 3;
        /// 最大纹理槽数量
        static const uint32_t MaxTextureSlots = 32;
        /// @brief  最大精灵个数
        static const uint32_t MaxSpriteCount = 100;

        static const uint32_t QuadVertexCount = 4;
        static const uint32_t MaxQuadIndices = 6;

        Ref<VertexArray> TriangleVertexArray;
        Ref<VertexBuffer> TriangleBuffer;
        Ref<Shader> TriangleShader;
        Vector3 TriangleVertexPositions[3];
        TriangleVertex *TriangleVertices = nullptr;
        TriangleVertex *TriangleVerticesPtr = nullptr;
        uint32_t TriangleIndexCount = 0;
        /// 旧裸数组三角形路径的容量计数（与 TriangleIndexCount 同步，供 100/101 边界判定）
        PrimitiveBatchCounter TriangleCounter;

        // TriangleBatch triangleBatch;

        // Ref<VertexArray> QuadVertexArray;
        // Ref<VertexBuffer> QuadBuffer;
        // Ref<Shader> QuadShader;
        // Vector4 QuadVertexPosition[4];
        // QuadVertex *QuadVertices = nullptr;
        // QuadVertex *QuadVerticesPtr = nullptr;

        // uint32_t QuadIndexCount = 0;
        QuadBatch quadBatch;

        // circle
        Ref<VertexArray> CircleVertexArray;
        Ref<VertexBuffer> CircleBuffer;
        Ref<Shader> CircleShader;
        Vector3 CircleVertexPosition;
        CircleVertex *CircleVertices = nullptr;
        CircleVertex *CircleVerticesPtr = nullptr;
        /// 注意：圆的批次尚未实现（Init 里是空的），StartBatch 也还没有重置这些成员。
        /// 实现圆时必须同步在 StartBatch 里重置 CircleIndexCount / CircleVerticesPtr。
        uint32_t CircleIndexCount = 0;

        // Sprite —— 顶点/索引缓冲与纹理槽表都由 SpriteBatch 自管（RAII，不再手动 delete）
        SpriteBatch spriteBatch;

        /// 纹理来源（由 AssetManager 实现，Application 注入）。
        ///
        /// 渲染器**不持有纹理对象**：只在绑定的瞬间借一个 Texture* 调 Bind()。
        /// 也没有自己的"句柄→id"映射缓存 —— ITextureSource::GetTexture(handle)
        /// 就是唯一入口，内部已完成 memoize，渲染器不需要第二层缓存。
        ITextureSource *TextureSource{nullptr};

        struct CameraData
        {
            Matrix4 ViewProjectionMatrix;
        };

        Ref<UniformBuffer> CameraUniformBuffer;

        Renderer2D::Statistics Stats;

        BatchStatistics BatchStats;

        /// 无窗口/GL 测试模式：Flush 只记录批次快照，不提交 GPU。
        bool Headless{false};
        Renderer2D::BatchObserver OnBatchFlushed;
    };

    static_assert(Renderer2D::RecordedTextureSlotCount == SpriteBatch::kMaxTextureSlots,
                  "BatchRecord 的槽表长度必须与 SpriteBatch 的纹理槽数量一致");

    static Renderer2DData s_Data;

    void Renderer2D::Init(ITextureSource *textureSource)
    {
        s_Data.TextureSource = textureSource;
        s_Data.Headless = false;
        s_Data.OnBatchFlushed = nullptr;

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

            // 增加顶点 数据
            s_Data.TriangleVertexPositions[0] = {-0.5, -0.5, 0.0};
            s_Data.TriangleVertexPositions[1] = {0.5, -0.5, 0.0};
            s_Data.TriangleVertexPositions[2] = {0.0, 0.5, 0.0};

            delete[] trianglesIndices; // 释放索引数组
            // s_Data.triangleBatch.Init(s_Data.MaxTriangles);
        }

        // Quad
        {

            // s_Data.QuadVertexArray = VertexArray::Create();
            // s_Data.QuadBuffer = VertexBuffer::Create(sizeof(QuadVertex));
            // s_Data.QuadBuffer->SetLayout({{ShaderDatatType::Float3, "a_WorldPosition"},
            //                               {ShaderDatatType::Float4, "a_Color"}});

            // s_Data.QuadVertices = new QuadVertex[4];
            // s_Data.QuadVertexPosition[0] = {-0.5f, -0.5f, 0.0f, 1.0f};
            // s_Data.QuadVertexPosition[1] = {0.5f, -0.5f, 0.0f, 1.0f};
            // s_Data.QuadVertexPosition[2] = {0.5f, 0.5f, 0.0f, 1.0f};
            // s_Data.QuadVertexPosition[3] = {-0.5f, 0.5f, 0.0f, 1.0f};

            // // 顶点数据，围成一个矩形
            // uint32_t *quadIndices = new uint32_t[6 * 2];
            // uint32_t offset = 0;
            // for (uint32_t i = 0; i < 2 * s_Data.QuadIndexCount; i += 6)
            // {
            //     quadIndices[i + 0] = offset + 0;
            //     quadIndices[i + 1] = offset + 1;
            //     quadIndices[i + 2] = offset + 2;

            //     quadIndices[i + 3] = offset + 2;
            //     quadIndices[i + 4] = offset + 3;
            //     quadIndices[i + 5] = offset + 0;

            //     offset += 4;
            // }

            // Ref<IndexBuffer> quadIndexBuffer = IndexBuffer::Create(quadIndices, 2);
            // s_Data.QuadVertexArray->SetIndexBuffer(quadIndexBuffer);

            // delete[] quadIndices;

            // s_Data.QuadShader = Shader::Create("Quad", "BambooAssets/Shaders/triangle.vert", "BambooAssets/Shaders/triangle.frag");
            // s_Data.QuadVertexArray->AddVertexBuffer(s_Data.QuadBuffer);
            s_Data.quadBatch.Init(100);
        }
        // circle
        {
            // TODO(渲染): 圆的批次尚未实现 —— 需要 CircleVertexArray / CircleBuffer /
            // CircleShader(CircleVertex 布局) 与索引表，并补齐 DrawCircle 的顶点写入。
        }
        // Sprite
        {
            s_Data.CameraUniformBuffer = UniformBuffer::Create(sizeof(Renderer2DData::CameraData), 0);

            // 精灵批次自己管理顶点/索引缓冲与纹理槽表，
            // 所以这里不再需要 new[] 顶点数组、手写索引、以及手动 delete。
            s_Data.spriteBatch.Init(s_Data.MaxSpriteCount);
            s_Data.spriteBatch.BeginBatch(); // 初始化槽表（Init 只建缓冲，不开启批次）

            // 白纹理不需要在这里创建：它由资源层持有，
            // 绑定时以"无效句柄"向 ITextureSource 借即可。渲染器不持有任何纹理对象。
        }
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

        // 与 Init 的 Quad/Sprite 路径一致，只分配 CPU 顶点存储（batch 容量仍为 100）。
        s_Data.quadBatch.InitStorage(100);
        s_Data.quadBatch.BeginBatch();
        s_Data.spriteBatch.InitStorage(s_Data.MaxSpriteCount);
        s_Data.spriteBatch.BeginBatch();

        s_Data.Stats = {};
        s_Data.BatchStats = {};
    }

    void Renderer2D::BeginScene()
    {
        StartBatch();
    }

    void Renderer2D::BeginScene(const Camera &camera)
    {
        Matrix4 viewProjection = camera.GetViewProjection();
        s_Data.CameraUniformBuffer->SetData(&viewProjection, sizeof(Renderer2DData::CameraData));
        StartBatch();
    }

    void Renderer2D::EndScene()
    {
        Flush();
    }

    void Renderer2D::StartBatch()
    {
        s_Data.TriangleIndexCount = 0;
        s_Data.TriangleVerticesPtr = s_Data.TriangleVertices;
        s_Data.TriangleCounter.BeginBatch();
        // s_Data.triangleBatch.BeginBatch();

        s_Data.quadBatch.BeginBatch();

        // 精灵批次的槽表在这里按"批次"重置（只保留槽 0 的白纹理），
        // 不再由 Renderer2D 维护一份跨批次累积的槽表。
        s_Data.spriteBatch.BeginBatch();

        s_Data.Stats.DrawCalls = 0;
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
            record.TriangleCount = s_Data.TriangleCounter.Count();
            record.QuadCount = s_Data.quadBatch.PrimitiveCount();
            record.SpriteCount = s_Data.spriteBatch.PrimitiveCount();
            if (record.SpriteCount > 0)
            {
                record.SpriteSlotCount = s_Data.spriteBatch.UsedSlotCount();
                for (uint32_t slot = 0; slot < record.SpriteSlotCount; ++slot)
                {
                    record.SpriteSlotHandles[slot] = s_Data.spriteBatch.GetSlotHandle(slot);
                }
                const auto *spriteVertices = s_Data.spriteBatch.SubmittedVertices();
                record.LastSpriteTexIndex =
                    spriteVertices[s_Data.spriteBatch.SubmittedVertexCount() - 1].texIndex;
            }
            if ((record.TriangleCount + record.QuadCount + record.SpriteCount) > 0 &&
                s_Data.OnBatchFlushed)
            {
                s_Data.OnBatchFlushed(record);
            }
            return;
        }

        if (s_Data.TriangleIndexCount > 0)
        {
            uint32_t dataSize = std::distance(s_Data.TriangleVertices, s_Data.TriangleVerticesPtr) * sizeof(*s_Data.TriangleVertices);

            s_Data.TriangleBuffer->SetData(s_Data.TriangleVertices, dataSize);

            s_Data.TriangleVertexArray->Bind();
            s_Data.TriangleShader->Bind();

            RendererCommand::DrawIndexed(s_Data.TriangleVertexArray, s_Data.TriangleIndexCount);

            s_Data.Stats.DrawCalls++;
        }

        // if (s_Data.QuadIndexCount > 0)
        // {
        //     uint32_t dataSize = std::distance(s_Data.QuadVertices, s_Data.QuadVerticesPtr) * sizeof(*s_Data.QuadVertices);
        //     s_Data.QuadBuffer->SetData(s_Data.QuadVertices, dataSize);

        //     s_Data.QuadVertexArray->Bind();
        //     s_Data.QuadShader->Bind();

        //     RendererCommand::DrawIndexed(s_Data.QuadVertexArray, s_Data.QuadIndexCount);
        //     s_Data.Stats.DrawCalls++;
        // }
        s_Data.quadBatch.Flush(s_Data.BatchStats);

        // 精灵批次：绑定纹理是**渲染器**的责任（批次只暴露"用了哪些槽、每个槽是哪个句柄"）。
        // 顺序必须是"先绑、后画"。
        // 绑定走 Texture::Bind() —— 唯一的绑定位：渲染器只借用纹理对象（不持有、
        // 不参与引用计数），GPU 调用仍由后端实现负责。
        if (!s_Data.spriteBatch.IsEmpty() && s_Data.TextureSource)
        {
            for (uint32_t slot = 0; slot < s_Data.spriteBatch.UsedSlotCount(); ++slot)
            {
                // GetTexture(无效句柄) 会返回白纹理，所以"没有贴图"不需要额外分支
                Texture *texture = s_Data.TextureSource->GetTexture(s_Data.spriteBatch.GetSlotHandle(slot));
                if (texture)
                {
                    texture->Bind(slot);
                }
            }
        }

        s_Data.spriteBatch.Flush(s_Data.BatchStats);
    }

    void Renderer2D::DrawTriangle(const Vector3 &position, const Color &color)
    {
        // ⚠️ 已知缺陷（PP1-7）：
        //   1) 硬编码 1280/720 做坐标换算，换分辨率即错位；
        //   2) 算出的 inPos 从未被使用 —— 传入的 position 实际被忽略；
        //   3) 缩放硬编码 0.5，三角形永远画在原点附近。
        // 正确做法：位置/缩放/旋转统一由变换矩阵参与，绘制函数不再接收裸坐标。

        Vector3 inPos = Vector3(position.x / 1280, position.y / 720, 0);

        float scale = 0.5f;
        Matrix3 m3 = Matrix3::Scale(scale, scale, scale);

        // 旧裸数组路径每批最多 MaxTriangles 个三角形；在第 101 个写入前先结束当前批。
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
        // s_Data.triangleBatch.Submit(localMatrix,color);
    }

    void Renderer2D::DrawQuad(const Vector2 &position, const Vector2 &size, const Color &color)
    {
        // 顺序必须是"先缩放、后平移"：
        // Translate(p) * Scale(s) 作用在 (0,0,0,1) 上得到 (p, 1)；
        // 反过来 Scale(s) * Translate(p) 会把平移量也乘上缩放，位置就错了。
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
        // 三个 DrawQuad 重载共用：第 101 个 quad 在写入前先 Flush 当前批并开新批。
        if (s_Data.quadBatch.IsFull())
        {
            NextBatch();
        }
        s_Data.quadBatch.Submit(localMatrix, color);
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
    }

    void Renderer2D::Shutdown()
    {
        // 三角形仍走老的裸指针路径，需要手动释放；
        // 四边形与精灵已改为批次自管（vector + Ref），由 RAII 释放，不再 delete。
        delete[] s_Data.TriangleVertices;
        s_Data.TriangleVertices = nullptr;
        s_Data.TriangleVerticesPtr = nullptr;

        s_Data.quadBatch.ShutDown();
        s_Data.spriteBatch.ShutDown();
        // 纹理对象不归渲染器所有，这里只断开来源，不释放
        s_Data.TextureSource = nullptr;
        s_Data.OnBatchFlushed = nullptr;
        s_Data.Headless = false;
    }
}
