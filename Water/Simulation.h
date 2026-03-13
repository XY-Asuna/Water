#pragma once
#include <vulkan/vulkan.h>
#include "VulkanContext.h"
#include <cstdint>
#include <vk_mem_alloc.h>

class Simulation {
public:
    Simulation() = default;
    ~Simulation();

    Simulation(const Simulation&) = delete;
    Simulation& operator=(const Simulation&) = delete;

    // 初始化仿真模块
    // - numParticles: 粒子总数
    // 内部创建粒子缓冲区（位置、速度等），并启用 BufferDeviceAddress
    void init(VulkanContext* vkCtx, uint32_t numParticles);

    // 清理资源
    void cleanup();

    // 更新仿真（计算着色器调度）
    // - computeQueue: 提交计算命令的队列
    // - signalSemaphore: 计算完成后发出的 Timeline Semaphore
    // - signalValue: 计算完成后信号量达到的值（通常为当前帧号）
    void update(VkQueue computeQueue, VkSemaphore signalSemaphore, uint64_t signalValue);

    // 获取粒子缓冲区（供渲染器使用）
    VkBuffer getParticleBuffer() const;

    // 获取粒子缓冲区的设备地址（可用于着色器直接访问）
    VkDeviceAddress getParticleBufferAddress() const;

    // 获取当前仿真步骤（已完成的最新帧号，用于同步）
    uint64_t getCurrentStep() const;

    // （可选）提供 CPU 映射接口以便初始化粒子数据
    void* mapParticleBuffer();
    void unmapParticleBuffer();

private:
    VulkanContext* vkCtx = nullptr;
    uint32_t numParticles = 0;
    VkBuffer particleBuffer = VK_NULL_HANDLE;
    VmaAllocation particleAllocation = VK_NULL_HANDLE;
    VkDeviceAddress particleBufferAddress = 0;
    VkDeviceSize particleBufferSize = 0;
    VkCommandPool computeCommandPool = VK_NULL_HANDLE;
    VkCommandBuffer computeCommandBuffer = VK_NULL_HANDLE;
    void* mappedPtr = nullptr;
    uint64_t currentStep = 0;
    bool initialized = false;
};