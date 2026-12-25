#include "Camera.h"

namespace Bamboo
{
    Camera::Camera()
    {
        ReCalculateProjectionMatrix();
    }

    void Camera::SetOrthographic(float size, float nearClip, float farClip)
    {
        m_OrthographicSize = size;
        m_OrthographicNear = nearClip;
        m_OrthographicFar = farClip;
        m_ProjectionType = ProjectionType::Orthographic;
        ReCalculateProjectionMatrix();
    }

    void Camera::SetViewportSize(uint32_t width, uint32_t height)
    {
        // 0 尺寸（最小化/异常 resize）不破坏上一个有效投影。
        if (width == 0 || height == 0)
        {
            return;
        }

        m_ViewportWidth = width;
        m_ViewportHeight = height;
        ReCalculateProjectionMatrix();
    }

    void Camera::ReCalculateProjectionMatrix()
    {
        if (m_ViewportWidth == 0 || m_ViewportHeight == 0)
        {
            return;
        }

        m_AspectRatio = static_cast<float>(m_ViewportWidth) / static_cast<float>(m_ViewportHeight);

        if (m_ProjectionType == ProjectionType::Orthographic)
        {
            // size 是半高；宽度由半高 * 宽高比推导，不再从 viewport 高度覆盖。
            const float halfHeight = m_OrthographicSize;
            const float halfWidth = halfHeight * m_AspectRatio;
            const float left = -halfWidth;
            const float right = halfWidth;
            const float bottom = -halfHeight;
            const float top = halfHeight;

            m_CameraData.left = left;
            m_CameraData.right = right;
            m_CameraData.bottom = bottom;
            m_CameraData.top = top;
            m_ProjectionMatrix = Matrix4::Orthographic(left, right, bottom, top, m_OrthographicNear, m_OrthographicFar);
        }
        else
        {
            // 透视投影尚未实现：保留单位阵作为确定性、有限的占位（不产生 NaN/Inf）。
            m_ProjectionMatrix = Matrix4();
        }
    }

    Vector3 Camera::ScreenToWorldPosition(const Vector3 &screenPosition) const
    {
        if (m_ViewportWidth == 0 || m_ViewportHeight == 0)
        {
            return Vector3{0.0f, 0.0f, 0.0f};
        }

        Vector3 worldPosition;
        worldPosition.x = m_CameraData.left +
                          (screenPosition.x / static_cast<float>(m_ViewportWidth)) *
                              (m_CameraData.right - m_CameraData.left);
        worldPosition.y = m_CameraData.bottom +
                          (screenPosition.y / static_cast<float>(m_ViewportHeight)) *
                              (m_CameraData.top - m_CameraData.bottom);
        worldPosition.z = 0.0f;
        return worldPosition;
    }

    Vector3 Camera::PixelSizeToWorldSize(const Vector2 &pixelSize) const
    {
        if (m_ViewportWidth == 0 || m_ViewportHeight == 0)
        {
            return Vector3{0.0f, 0.0f, 0.0f};
        }

        Vector3 worldSize;
        worldSize.x = (pixelSize.x / static_cast<float>(m_ViewportWidth)) *
                      (m_CameraData.right - m_CameraData.left);
        worldSize.y = (pixelSize.y / static_cast<float>(m_ViewportHeight)) *
                      (m_CameraData.top - m_CameraData.bottom);
        worldSize.z = 1.0f;
        return worldSize;
    }

    Matrix4 Camera::GetViewProjection() const
    {
        return m_ProjectionMatrix * m_ViewMatrix;
    }
}
