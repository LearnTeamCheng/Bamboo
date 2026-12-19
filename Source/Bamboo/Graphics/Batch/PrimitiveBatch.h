#pragma once
#include <cstdint>
#include <vector>
#include "BatchState.h"
#include "../VertexArray.h"
#include "../Shader.h"
#include "../../Core/Ref.h"
#include "../RendererCommand.h"

namespace Bamboo
{
    struct PrimitiveData
    {
        /// @brief 顶点 
        uint32_t vertsPerPrimitive{0};
        /// @brief 索引
        uint32_t indicesPerPrimitive{0};
        uint32_t maxCount{0};
    };

    struct BatchStatistics
    {
        uint32_t DrawCalls{0};
        uint32_t PrimitiveCount{0};
    };

    /// @brief 图元批次的公共实现（CRTP 静态多态）。
    ///
    /// **这里刻意没有任何虚函数**：TDerived 在编译期已知，派生类通过 CRTP 回调
    /// （GetVertexLayout / CreateIndexBuffer / GetShader），无需运行时分发、无 vtable。
    /// 需要额外 GPU 状态的批次（如 SpriteBatch 的纹理槽）通过提供**同名非虚方法**
    /// 并在自己的实现里显式调用基类版本来扩展 —— 调用点是具体类型，所以依然零开销。
    template <typename TDerived, typename TVertex>
    class PrimitiveBatch
    {
    public:
        explicit PrimitiveBatch(const PrimitiveData &data) : m_BatchData(data) {}

        void Init(uint32_t maxCount)
        {
            InitStorage(maxCount);

            auto *self = static_cast<TDerived *>(this);

            m_VAO = VertexArray::Create();
            m_VBO = VertexBuffer::Create(
                maxCount * m_BatchData.vertsPerPrimitive * sizeof(TVertex));
            m_VBO->SetLayout(self->GetVertexLayout());
            m_VAO->AddVertexBuffer(m_VBO);
            m_VAO->SetIndexBuffer(self->CreateIndexBuffer());
            m_Shader = self->GetShader();
        }

        /// @brief 只设置容量并分配 CPU 顶点存储，不创建任何 GPU 资源。
        ///
        /// Init() 会先调用这里；无窗口/GL 的回归测试可直接用它驱动真实的 Submit 路径。
        void InitStorage(uint32_t maxCount)
        {
            m_BatchData.maxCount = maxCount;
            m_Vertices.resize(static_cast<size_t>(maxCount) * m_BatchData.vertsPerPrimitive);
            m_WrittenVertices = 0;
            m_IndexCount = 0;
            m_Counter.BeginBatch();
        }

        void BeginBatch()
        {
            m_WrittenVertices = 0;
            m_IndexCount = 0;
            m_Counter.BeginBatch();
        }

        void Flush(BatchStatistics &stats)
        {
            if (m_IndexCount == 0)
                return;

            m_VBO->SetData(m_Vertices.data(),
                           m_WrittenVertices * sizeof(TVertex));
            m_VAO->Bind();
            m_Shader->Bind();
            RendererCommand::DrawIndexed(m_VAO, m_IndexCount);

            stats.DrawCalls++;
            stats.PrimitiveCount += m_IndexCount / m_BatchData.indicesPerPrimitive;
        }

        void ShutDown()
        {
            m_VAO = nullptr;
            m_VBO = nullptr;
            m_Shader = nullptr;
            m_Vertices.clear();
            m_Vertices.shrink_to_fit();
            m_WrittenVertices = 0;
            m_IndexCount = 0;
            m_Counter.BeginBatch();
        }

        bool IsEmpty() const { return m_IndexCount == 0; }
        bool IsFull() const { return m_Counter.IsFull(m_BatchData.maxCount); }
        uint32_t PrimitiveCount() const
        {
            return m_IndexCount / m_BatchData.indicesPerPrimitive;
        }

        /// @brief 当前批次已写入的只读 CPU 顶点；未 Init/InitStorage 时为空。
        const TVertex *SubmittedVertices() const { return m_Vertices.data(); }
        uint32_t SubmittedVertexCount() const { return m_WrittenVertices; }

    protected:
        PrimitiveData m_BatchData;

        /// @brief 取下一个图元的顶点写入位置。
        ///
        /// 调用方必须先确认 !IsFull()；这里仍会断言兜底，防止绕过上层检查后越界写。
        TVertex *AllocVertex()
        {
            BAMBOO_ASSERT(!IsFull(),
                          "PrimitiveBatch is full —— 必须在提交前换批");
            BAMBOO_ASSERT(static_cast<size_t>(m_WrittenVertices) + m_BatchData.vertsPerPrimitive <= m_Vertices.size(),
                          "PrimitiveBatch CPU vertex storage is not initialized or too small");
            return m_Vertices.data() + m_WrittenVertices;
        }

        void Commit()
        {
            BAMBOO_ASSERT(!IsFull(), "PrimitiveBatch::Commit called while full");
            BAMBOO_ASSERT(static_cast<size_t>(m_WrittenVertices) + m_BatchData.vertsPerPrimitive <= m_Vertices.size(),
                          "PrimitiveBatch vertex storage overflow");
            BAMBOO_ASSERT(static_cast<uint64_t>(m_IndexCount) + m_BatchData.indicesPerPrimitive <=
                              static_cast<uint64_t>(m_BatchData.maxCount) * m_BatchData.indicesPerPrimitive,
                          "PrimitiveBatch index capacity exceeded");

            m_WrittenVertices += m_BatchData.vertsPerPrimitive;
            m_IndexCount += m_BatchData.indicesPerPrimitive;
            m_Counter.Commit(m_BatchData.maxCount);
        }

    private:
        std::vector<TVertex> m_Vertices;
        Ref<VertexArray> m_VAO;
        Ref<VertexBuffer> m_VBO;
        Ref<Shader> m_Shader;

        uint32_t m_WrittenVertices{0};
        uint32_t m_IndexCount{0};
        PrimitiveBatchCounter m_Counter;
    };
}
