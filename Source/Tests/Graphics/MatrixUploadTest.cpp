#include <gtest/gtest.h>

#include "Graphics/MatrixUpload.h"
#include "Math/Matrix4.h"
#include "Math/Vector3.h"

#include <cmath>

namespace
{
    struct Clip4
    {
        float x, y, z, w;
    };

    Clip4 ApplyCpuRowMajor(const Bamboo::Matrix4 &m, const Clip4 &v)
    {
        const float *d = m.GetData();
        return {
            d[0] * v.x + d[1] * v.y + d[2] * v.z + d[3] * v.w,
            d[4] * v.x + d[5] * v.y + d[6] * v.z + d[7] * v.w,
            d[8] * v.x + d[9] * v.y + d[10] * v.z + d[11] * v.w,
            d[12] * v.x + d[13] * v.y + d[14] * v.z + d[15] * v.w,
        };
    }

    // 模拟把 Matrix4 的原始 float[16] 字节交给按 column-major 解释的 GL：
    // GL 的 (row, col) 来自 data[col * 4 + row]。
    Clip4 ApplyGLColumnMajorBytes(const Bamboo::Matrix4 &m, const Clip4 &v)
    {
        const float *d = m.GetData();
        return {
            d[0] * v.x + d[4] * v.y + d[8] * v.z + d[12] * v.w,
            d[1] * v.x + d[5] * v.y + d[9] * v.z + d[13] * v.w,
            d[2] * v.x + d[6] * v.y + d[10] * v.z + d[14] * v.w,
            d[3] * v.x + d[7] * v.y + d[11] * v.z + d[15] * v.w,
        };
    }

    void ExpectSameClip(const Clip4 &cpu, const Clip4 &gpu)
    {
        ASSERT_NE(cpu.w, 0.0f);
        ASSERT_NE(gpu.w, 0.0f);
        EXPECT_NEAR(gpu.x / gpu.w, cpu.x / cpu.w, 1e-5f);
        EXPECT_NEAR(gpu.y / gpu.w, cpu.y / cpu.w, 1e-5f);
        EXPECT_NEAR(gpu.z / gpu.w, cpu.z / cpu.w, 1e-5f);
    }
}

TEST(MatrixUploadTest, RawRowMajorBytesAreMisreadByGLColumnMajor)
{
    const Bamboo::Matrix4 projection =
        Bamboo::Matrix4::Orthographic(-32.0f, 32.0f, -32.0f, 32.0f, -10.0f, 10.0f);
    const Bamboo::Matrix4 view =
        Bamboo::Matrix4::Translate(Bamboo::Vector3{-10.0f, -5.0f, 0.0f});
    const Bamboo::Matrix4 vp = projection * view;
    const Clip4 world{10.0f, 5.0f, 0.0f, 1.0f};

    const Clip4 cpu = ApplyCpuRowMajor(vp, world);
    const Clip4 rawGpu = ApplyGLColumnMajorBytes(vp, world);
    ASSERT_FLOAT_EQ(cpu.w, 1.0f);
    EXPECT_NEAR(cpu.x / cpu.w, 0.0f, 1e-5f);
    EXPECT_NEAR(cpu.y / cpu.w, 0.0f, 1e-5f);
    // 原始 row-major 字节被 GL 当作 column-major：平移进了 w 行，透视除法后偏移。
    EXPECT_GT(std::fabs(rawGpu.x / rawGpu.w - cpu.x / cpu.w), 0.01f);
}

TEST(MatrixUploadTest, TransposedUploadMatchesCpuRowMajorProjection)
{
    const Bamboo::Matrix4 projection =
        Bamboo::Matrix4::Orthographic(-32.0f, 32.0f, -32.0f, 32.0f, -10.0f, 10.0f);
    const Bamboo::Matrix4 views[] = {
        Bamboo::Matrix4::Translate(Bamboo::Vector3{-10.0f, -5.0f, 0.0f}),
        Bamboo::Matrix4::RotateZ(0.37f) *
            Bamboo::Matrix4::Translate(Bamboo::Vector3{-10.0f, -5.0f, 0.0f}),
    };
    const Bamboo::Vector3 points[] = {
        Bamboo::Vector3{0.0f, 0.0f, 0.0f},
        Bamboo::Vector3{10.0f, 5.0f, 0.0f},
        Bamboo::Vector3{16.0f, -7.0f, 0.0f},
    };

    for (const Bamboo::Matrix4 &view : views)
    {
        const Bamboo::Matrix4 vp = projection * view;
        const Bamboo::Matrix4 upload = Bamboo::TransposeForGLUpload(vp);
        for (const Bamboo::Vector3 &point : points)
        {
            const Clip4 world{point.x, point.y, point.z, 1.0f};
            const Clip4 cpu = ApplyCpuRowMajor(vp, world);
            const Clip4 gpu = ApplyGLColumnMajorBytes(upload, world);
            ExpectSameClip(cpu, gpu);
        }
    }
}
