#pragma once
#include <cstdint>
#include "../Bamboo/Core/Ref.h"
#include "../Bamboo/Math/Vector2.h"
#include "../Bamboo/Math/Vector3.h"
#include "../Bamboo/Math/Matrix4.h"
namespace Bamboo
{
    class Camera
    {
    public:
        enum class ProjectionType
        {
            Orthographic,
            Perspective
        };

    public:
        /// @brief 默认构造为正交像素相机：视口 1280x720、半高 360、有限投影。
        Camera();
        ~Camera() = default;

        /// @brief 设置正交投影；size 为半高（half-height，世界单位）。
        /// 若视口有效则立即重算投影；near/far 分别对应正交投影的 zNear/zFar。
        void SetOrthographic(float size, float nearClip, float farClip);

        Matrix4 GetProjection() const { return m_ProjectionMatrix; }
        /// @brief 投影 * 视图；视图矩阵由 CameraSystem 从相机 Transform world 的逆写入。
        Matrix4 GetViewProjection() const;

        /// @brief 更新视口；任一维度为 0 时忽略并保留上一个有效视口状态。
        void SetViewportSize(uint32_t width, uint32_t height);

        /// @brief 正交半高（世界单位）。
        float GetOrthographicSize() const { return m_OrthographicSize; }
        float GetAspectRatio() const { return m_AspectRatio; }

        size_t GetViewportWidth() const { return m_ViewportWidth; }
        size_t GetViewportHeight() const { return m_ViewportHeight; }

        /// @brief 视口到正交投影平面的世界坐标；视口无效时返回零向量。
        Vector3 ScreenToWorldPosition(const Vector3 &screenPos) const;
        /// @brief 像素尺寸到世界尺寸；视口无效时返回零向量。
        Vector3 PixelSizeToWorldSize(const Vector2 &pixelSize) const;

        /// @brief 旧兼容 API；主相机选择以 CameraComponent::primary 为准。
        void SetPrimaryCamera(bool primary) { m_PrimaryCamera = primary; }
        bool IsPrimaryCamera() const { return m_PrimaryCamera; }

        void SetView(Matrix4 view) { m_ViewMatrix = view; }
        const Matrix4 &GetView() const { return m_ViewMatrix; }

    protected:
        void ReCalculateProjectionMatrix();

    private:
        float m_AspectRatio = 16.0f / 9.0f;
        float m_OrthographicSize = 360.0f;
        float m_OrthographicNear = -10.0f;
        float m_OrthographicFar = 10.0f;

        uint32_t m_ViewportWidth = 1280;
        uint32_t m_ViewportHeight = 720;

        Matrix4 m_ProjectionMatrix;
        Matrix4 m_ViewMatrix;
        ProjectionType m_ProjectionType{ProjectionType::Orthographic};

        struct CameraData
        {
            float left{0.0f};
            float right{0.0f};
            float bottom{0.0f};
            float top{0.0f};
        };

        CameraData m_CameraData;
        /// @brief 旧兼容标志；CameraSystem/RendererSystem 不依赖它选择主相机。
        bool m_PrimaryCamera = false;
    };

}
