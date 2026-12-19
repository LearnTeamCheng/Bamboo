#pragma once

#include "./Math/Vector2.h"
#include "./Math/Vector3.h"
#include "./Math/Matrix4.h"
#include "./Math/Color.h"
#include "./Graphics/ITextureSource.h"
#include "./Assets/AssetHandle.h"
#include <array>
#include <string>

namespace Bamboo
{
    class Camera;

    /// @brief 2D 渲染器：有状态的批处理器 + 绘制入口。
    ///
    /// 关于纹理：它**不持有任何纹理对象**。需要纹理时，把 AssetHandle 交给注入的
    /// ITextureSource（由资源层实现）换回一个**借用**的 Texture*，调 Bind(slot) 后放手。
    /// 渲染器不知道纹理从哪来、也不参与它的生命周期。
    ///
    /// 因此 DrawSprite 收的是 **AssetHandle**（可序列化的资源身份）：
    /// 调用方（收集系统）不需要解析资源，也不需要知道纹理是什么。
    class Renderer2D
    {
    public:
        /// @param textureSource 纹理视图来源，可为空（此时所有精灵画白纹理）。
        ///        由 Application 在初始化时传入 AssetManager。
        static void Init(ITextureSource *textureSource = nullptr);

        static void BeginScene();
        static void BeginScene(const Camera &camera);
        static void EndScene();
        static void Shutdown();

        static void DrawQuad(const Vector2 &position, const Vector2 &size, const Color &color);
        static void DrawQuad(const Vector3 &position, const Vector2 &size, const Color &color);
        static void DrawQuad(const Matrix4 &localMatrix, const Color &color);

        static void DrawCircle(const Vector2 &center, float radius, const Color &color);

        /// @brief 绘制精灵。uv 不传表示用整张图（摆场景时只需要给 size）。
        ///
        /// handle 无效（或未加载）时自动回落到白纹理，调用方不需要处理这种情况。
        static void DrawSprite(const Matrix4 &localMatrix, const Color &color, AssetHandle handle);
        static void DrawSprite(const Matrix4 &localMatrix, const Color &color,
                               const std::array<Vector2, 4> &uv, AssetHandle handle);

        static void DrawTriangle(const Vector3 &position, const Color &color);

        struct Statistics
        {
            int DrawCalls{0};
        };

    private:
        static void StartBatch();
        static void NextBatch();
        static void Flush();
        static void SubmitQuad(const Matrix4 &localMatrix, const Color &color);
        static void SubmitSprite(const Matrix4 &localMatrix, const Color &color,
                                 const std::array<Vector2, 4> &uv, AssetHandle handle);
    };
};
