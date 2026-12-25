#pragma once

#include "../Math/Matrix4.h"

namespace Bamboo
{
    /// @brief 将 CPU row-major 的 Matrix4 转成 OpenGL column-major 原始 float[16] 所需的形式。
    ///
    /// CPU 侧所有矩阵数学保持 row-major；仅在写入 UBO 或调用 glUniformMatrix4fv 之前调用。
    inline Matrix4 TransposeForGLUpload(const Matrix4 &matrix)
    {
        return matrix.Transpose();
    }
}
