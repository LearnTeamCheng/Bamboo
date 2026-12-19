#pragma once
#include "PrimitiveBatch.h"

namespace Bamboo
{
    struct QuadVertexLayout
    {
        Vector3 position;
        Color color;
    };
    class QuadBatch : public PrimitiveBatch<QuadBatch, QuadVertexLayout>
    {
    public:
        QuadBatch() : PrimitiveBatch({.vertsPerPrimitive = 4,
                                      .indicesPerPrimitive = 6})
        {
        }

        BufferLayout GetVertexLayout() const
        {
            return {
                {ShaderDatatType::Float3, "a_WorldPosition"},
                {ShaderDatatType::Float4, "a_Color"},
            };
        }

        Ref<IndexBuffer> CreateIndexBuffer() const
        {
            const uint32_t n = m_BatchData.maxCount;
            const uint32_t ipp = m_BatchData.indicesPerPrimitive; // 每个图元的索引数（四边形 = 6）

            std::vector<uint32_t> indices(n * ipp);
            uint32_t offset = 0;

            // 注意：i 遍历的是**索引数组的下标**，所以边界必须是"索引总数 n * ipp"，
            // 不能写成 i < n（n 是图元数）。写成 i < n 会让循环只跑 1/6 次，
            // 剩下的索引保持为 0 —— 那些图元会退化成指向顶点 0 的零面积三角形。
            for (uint32_t i = 0; i < n * ipp; i += ipp)
            {
                indices[i + 0] = offset + 0;
                indices[i + 1] = offset + 1;
                indices[i + 2] = offset + 2;

                indices[i + 3] = offset + 2;
                indices[i + 4] = offset + 3;
                indices[i + 5] = offset + 0;

                offset += m_BatchData.vertsPerPrimitive;
            }
            return IndexBuffer::Create(indices.data(), (uint32_t)indices.size());
        }

        Ref<Shader> GetShader() const
        {
            return Shader::Create("Quad",
                                  "BambooAssets/Shaders/quad.vert",
                                  "BambooAssets/Shaders/quad.frag");
        }

        void Submit(const Matrix4 &transform, const Color &color)
        {
            BAMBOO_ASSERT(!IsFull(),
                          "QuadBatch is full —— Renderer2D::DrawQuad 应在提交前换批");
            QuadVertexLayout *v = AllocVertex();
            for (int i = 0; i < 4; ++i)
            {
                v[i].position = transform * kBasePositions[i];
                // v[i].position =  kBasePositions[i];
                v[i].color = color;
            }
            Commit();
        }

    private:
        static constexpr Vector3 kBasePositions[] = {
            {-0.5f, -0.5f, 0.0f},
            {0.5f, -0.5f, 0.0f},
            {0.5f, 0.5f, 0.0f},
            {-0.5f, 0.5f, 0.0f}

        };
    };
};
