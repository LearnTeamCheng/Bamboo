#include "AssetManager.h"

#include "ImageAsset.h"
#include "../Bamboo/Core/Log.h"

namespace Bamboo
{
    AssetManager::AssetManager()
    {
        CreateWhiteTexture();
    }

    AssetManager::~AssetManager()
    {
        // 先释放 GPU 纹理，再释放 CPU 资源
        m_WhiteTexture = nullptr;
        m_Textures.clear();
        m_Assets.clear();
    }

    void AssetManager::CreateWhiteTexture()
    {
        // 白纹理：所有"没有贴图"的绘制都落到它上面。
        // 由资源层持有，而不是让渲染器自己养一张 —— 保持"GPU 纹理只由 AssetManager 持有"。
        m_WhiteTexture = Texture2D::Create(TextureSpecification());
        if (!m_WhiteTexture)
        {
            BAMBOO_CORE_ERROR("AssetManager: failed to create white texture");
            return;
        }

        uint32_t whitePixel = 0xffffffff;
        m_WhiteTexture->SetData(&whitePixel, sizeof(uint32_t));
    }

    Texture *AssetManager::GetTexture(AssetHandle handle)
    {
        // 无效句柄 → 白纹理（"没有贴图"的统一回退）
        if (!handle.IsValid())
        {
            return m_WhiteTexture.get();
        }

        // 命中缓存：直接借出。这一层缓存就是"避免 Texture2D::Create 重复上传 GPU"的关键。
        auto it = m_Textures.find(handle);
        if (it != m_Textures.end())
        {
            return it->second.get();
        }

        // 还没上传过 → 取 CPU 位图并上传。
        // ⚠️ 必须按**具体类型**加载：Load<T> 用 T::StaticType() 决定工厂分支，
        //    而 Asset::StaticType() 是 None（基类无类型）→ 工厂查不到 → 恒为 nullptr。
        AssetHandle mutableHandle = handle;
        Ref<ImageAsset> image = Load<ImageAsset>(mutableHandle);
        if (!image)
        {
            BAMBOO_CORE_WARN("AssetManager::GetTexture: image not resolved, handle={}",
                             handle.GetUUID().Value());
            return m_WhiteTexture.get();
        }

        Ref<Texture2D> texture = Texture2D::Create(image);
        if (!texture)
        {
            return m_WhiteTexture.get();
        }

        m_Textures.emplace(handle, texture);
        return texture.get();
    }

    void AssetManager::UnloadAll()
    {
        for (auto &pair : m_Assets)
        {
            pair.second->Unload();
        }
        m_Assets.clear();
        m_Textures.clear(); // 白纹理单独持有，不受影响
    }

}
