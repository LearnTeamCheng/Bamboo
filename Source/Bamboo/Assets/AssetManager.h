#pragma once
#include <filesystem>
#include <string>
#include <mutex>

#include <unordered_map>
#include "../Bamboo/Core/Ref.h"
#include "../Bamboo/Core/Log.h"
#include "Assets/Asset.h"
#include "AssetFactory.h"
#include "AssetHandle.h"
#include "AssetDatabase.h"
#include "../Bamboo/Graphics/Texture.h"
#include "../Bamboo/Graphics/ITextureSource.h"
namespace Bamboo
{
    /// @brief 资源管理器 —— 同时也是**纹理的唯一持有者**。
    ///
    /// 它实现 ITextureSource：渲染层可以"按 id 拿纹理视图"（借用），
    /// 既不必持有纹理对象，也不必依赖 AssetManager 本身。
    /// GPU 纹理的唯一持有者在这里，参见 docs/README.md §3.3 的资源链路。
    class AssetManager : public ITextureSource
    {

    public:
        AssetManager();
        ~AssetManager();

        // ---- ITextureSource ----
        /// @brief 借出纹理（借用，不要保存）。
        ///
        /// 这是渲染层取纹理的**唯一入口**：必要时会顺带完成 ImageAsset → GPU 纹理的
        /// 上传。所以渲染器既不需要 dynamic_cast，也不需要自己维护"句柄→id"映射。
        Texture *GetTexture(AssetHandle handle) override;

        template <typename T>
        Ref<T> Load(std::filesystem::path &path)
        {
            AssetHandle handle = m_Database.GetHandle(path);
            if (!handle.IsValid())
            {
                handle = AssetHandle(UUID::Generate());

                AssetMetadata metadata {
                    .handle = handle,
                    .type = T::StaticType(),
                    .path = path,
                };
                m_Database.Register(metadata);
            }

            return Load<T>(handle);
        }

        template <typename T>
        Ref<T> Load(AssetHandle &handle)
        {
            auto metadata =  m_Database.GetMetadata(handle);

            if(!metadata){
                BAMBOO_CORE_ERROR("Asset not found: {}",handle.GetUUID().Value());
                return nullptr;
            }

            auto it = m_Assets.find(handle);    
            if (it != m_Assets.end())
            {
                return std::dynamic_pointer_cast<T>(it->second);
            }

            auto asset = std::dynamic_pointer_cast<T>(
                m_AssetFactory.Create(metadata->type, *metadata));

            if(asset == nullptr){
                return nullptr;  
            }

            m_Assets.emplace(handle, asset);  

            return asset;
        }

        template <typename T>
        void Unload(AssetHandle &handle)
        {
            m_Assets.erase(handle);  
        }

        void UnloadAll() ;

        /// @brief 资源数据库（句柄 ↔ 路径 ↔ 类型）。
        /// 供场景构建/编辑器按路径查句柄、按句柄查元数据。
        AssetDatabase &GetDatabase() { return m_Database; }
        const AssetDatabase &GetDatabase() const { return m_Database; }

    private:
        /// @brief 创建"没有贴图"时使用的白纹理
        void CreateWhiteTexture();

        AssetFactory m_AssetFactory;
        std::unordered_map<AssetHandle, Ref<Asset>> m_Assets;

        /// 资源句柄 → GPU 纹理。**这是 GPU 纹理的唯一持有者。**
        ///
        /// 直接以 AssetHandle 为键（不再引入一层整数 id）：句柄本来就可序列化、
        /// 可哈希，多做一层映射只会带来"两个 id 空间"的混乱。
        std::unordered_map<AssetHandle, Ref<Texture2D>> m_Textures;
        /// 白纹理：InvalidHandle 对应的那一张，"没有贴图"时使用
        Ref<Texture2D> m_WhiteTexture;

        AssetDatabase m_Database;
    };

}
