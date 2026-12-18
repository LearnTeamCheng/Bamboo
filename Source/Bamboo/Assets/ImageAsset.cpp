#include <stb_image.h>

#include "../Bamboo/Core/Log.h"
#include "ImageAsset.h"
#include "Config.h"
namespace Bamboo
{
    ImageAsset::ImageAsset():m_Width(0),m_Height(0),m_Channels(0)
    {
        stbi_set_flip_vertically_on_load(1);
    }

    void ImageAsset::LoadFromFile(const std::filesystem::path& path)
    {
        // 必须解析成绝对路径：运行时工作目录是可执行文件目录（build/bin/Debug），
        // 而资源在 Source/BambooAssets 下，直接传相对路径给 stbi_load 会找不到文件。
        const std::filesystem::path fullPath = ResolveAssetPath(path);

        int width, height, channels;
        unsigned char *data = stbi_load(fullPath.string().c_str(), &width, &height, &channels, 0);
        m_Path = path; // 保留调用方给的逻辑路径（跨机器可移植）
        if (data)
        {
            m_Width = width;
            m_Height = height;
            m_Channels = channels;
            
            size_t  size =static_cast<size_t> (width) * height * channels;

            m_Data.assign(data,data+ size);
            stbi_image_free(data);
            m_IsLoaded = true;
        }
        else
        {
            BAMBOO_CORE_ERROR("Failed to load image: {} (resolved: {})",
                              path.string(), fullPath.string());
        }
    }

    void ImageAsset::Unload()
    {
        m_Data.clear();
        m_Data.shrink_to_fit();
        m_Channels = 0;
        m_Height = 0;
        m_Width = 0;
    }

    ImageAsset::~ImageAsset() {
        Unload();
    }
}