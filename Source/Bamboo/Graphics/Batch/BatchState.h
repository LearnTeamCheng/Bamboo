#pragma once

#include "../../Assets/AssetHandle.h"
#include "../../Core/Assert.h"

#include <array>
#include <cstdint>

namespace Bamboo
{
    /// @brief 与窗口/GL 无关的图元容量计数：当前批次已提交图元数与边界判定。
    ///
    /// PrimitiveBatch 与 Renderer2D 的旧三角形裸数组路径共用这份状态机；测试可以直接
    /// 驱动它验证 100/101 的分批边界，不需要创建窗口或 OpenGL 上下文。
    class PrimitiveBatchCounter
    {
    public:
        void BeginBatch() { m_Count = 0; }

        bool IsFull(uint32_t capacity) const { return m_Count >= capacity; }
        uint32_t Count() const { return m_Count; }

        /// @brief 记录一个已经写入存储的图元；容量满时断言终止，避免继续越界写。
        void Commit(uint32_t capacity)
        {
            BAMBOO_ASSERT(m_Count < capacity,
                          "Primitive batch capacity exceeded: submit {} while capacity is {}",
                          m_Count, capacity);
            ++m_Count;
        }

    private:
        uint32_t m_Count{0};
    };

    /// @brief 一个批次的纹理槽表（只记录 AssetHandle，不持有纹理或 GL 状态）。
    ///
    /// 每批 32 个槽，槽 0 固定给白纹理（无效句柄也落到槽 0），其余最多 31 张不同的
    /// 有效纹理。只有"尚未占槽的有效新句柄遇到槽满"才需要换批；已占槽句柄可复用，
    /// 无效句柄用白槽，都不应仅因槽满而换批。
    class SpriteSlotTable
    {
    public:
        static constexpr uint32_t kMaxTextureSlots = 32;
        static constexpr uint32_t kWhiteSlot = 0;

        SpriteSlotTable() { Reset(); }

        /// @brief 清空槽表：槽 0 归白纹理，其余空出。
        void Reset()
        {
            m_SlotHandles.fill(AssetHandle{});
            m_UsedSlots = 1;
        }

        uint32_t UsedSlotCount() const { return m_UsedSlots; }

        const AssetHandle &GetSlotHandle(uint32_t slot) const
        {
            static const AssetHandle kInvalid{};
            return slot < kMaxTextureSlots ? m_SlotHandles[slot] : kInvalid;
        }

        bool Contains(const AssetHandle &handle) const
        {
            if (!handle.IsValid())
                return false;
            for (uint32_t slot = kWhiteSlot + 1; slot < m_UsedSlots; ++slot)
            {
                if (m_SlotHandles[slot] == handle)
                    return true;
            }
            return false;
        }

        /// @brief 提交这个句柄是否必须先换批（只考虑纹理槽）。
        /// @return 仅当句柄有效、尚未占槽，且 32 个槽已全部占用时为 true。
        bool RequiresNewBatch(const AssetHandle &handle) const
        {
            if (!handle.IsValid() || Contains(handle))
                return false;
            return m_UsedSlots >= kMaxTextureSlots;
        }

        /// @brief 取句柄对应的槽，没有就分配一个。无效句柄返回白槽。
        /// @return false 表示这是有效新句柄但槽已满，调用方必须在提交前换批。
        bool GetOrAllocate(const AssetHandle &handle, uint32_t &outSlot)
        {
            if (!handle.IsValid())
            {
                outSlot = kWhiteSlot;
                return true;
            }

            for (uint32_t slot = kWhiteSlot + 1; slot < m_UsedSlots; ++slot)
            {
                if (m_SlotHandles[slot] == handle)
                {
                    outSlot = slot;
                    return true;
                }
            }

            if (m_UsedSlots >= kMaxTextureSlots)
                return false;

            outSlot = m_UsedSlots++;
            m_SlotHandles[outSlot] = handle;
            return true;
        }

    private:
        std::array<AssetHandle, kMaxTextureSlots> m_SlotHandles{};
        uint32_t m_UsedSlots{1};
    };
}
