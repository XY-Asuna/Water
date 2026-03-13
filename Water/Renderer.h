#pragma once

#include "VulkanContext.h"

class Renderer
{
public:
	Renderer() = default;
	~Renderer() = default;
	Renderer(const Renderer&) = delete;
	Renderer& operator=(const Renderer&) = delete;
	void init(VulkanContext& context);
	void cleanup();
	void draw(
		VkQueue graphicsQueue, // 提交到哪个队列
		VkBuffer particleBuffer, // 粒子数据缓冲区
		VkSemaphore simulationSemaphore, // 等待模拟完成的信号量
		uint64_t waitValue,	// 等待时间线信号量的值
		uint32_t imageIndex); // 当前交换链图像索引 
	// void recreateSwapchainDependencies();

private:
	VulkanContext* vulkanContext = nullptr;
};
