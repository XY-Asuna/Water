#pragma once

#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>
#include <vk_mem_alloc.h>
#include <vector>

class VulkanContext
{
	//实例、设备、交换链、队列、命令池、VMA 分配器
public:
	VulkanContext() = default;
	~VulkanContext() { cleanup(); }

	VulkanContext(const VulkanContext&) = delete;
	VulkanContext& operator=(const VulkanContext&) = delete;

	void init(GLFWwindow* window);

	void cleanup();

	// --- 核心对象获取 ---
	VkInstance getInstance() const; // 获取 Vulkan 实例
	VkPhysicalDevice getPhysicalDevice() const; // 获取物理设备
	VkDevice getDevice() const; // 获取逻辑设备
	VkQueue getGraphicsQueue() const; // 获取图形队列
	VkQueue getComputeQueue() const; // 获取计算队列
	uint32_t getGraphicsQueueFamilyIndex() const; // 获取图形队列族索引
	uint32_t getComputeQueueFamilyIndex() const; // 获取计算队列族索引
	VmaAllocator getVmaAllocator() const; //

	// --- 交换链相关 ---
	VkSwapchainKHR getSwapchain() const; // 获取交换链
	VkExtent2D getSwapchainExtent() const; // 获取交换链图像的扩展（尺寸）
	VkFormat getSwapchainImageFormat() const; // 获取交换链图像格式
	const std::vector<VkImage>& getSwapchainImages() const; // 获取交换链图像列表
	const std::vector<VkImageView>& getSwapchainImageViews() const; // 获取交换链图像视图列表

	// --- 命令缓冲区相关 ---
	VkCommandBuffer createCommandBuffer(VkCommandPool commandPool, bool begin = false); // 创建命令缓冲区

	void submitCommandBuffer( // 提交命令缓冲区
		VkQueue queue, // 提交到哪个队列
		VkCommandBuffer cmdBuffer, // 要提交的命令缓冲区
		VkSemaphore waitSemaphore = VK_NULL_HANDLE, // 等待信号量
		VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, // 等待阶段
		VkSemaphore signalSemaphore = VK_NULL_HANDLE, // 完成后信号量
		VkFence fence = VK_NULL_HANDLE); // 提交命令缓冲区时使用的栅栏

	// --- 同步对象相关 ---
	VkSemaphore createTimelineSemaphore(uint64_t initialValue); // 创建时间线信号量

	// --- 呈现 ---
	VkResult acquireNextImage(uint64_t timeout, VkSemaphore signalSemaphore, uint32_t* imageIndex); // 获取下一个交换链图像

	VkResult present(uint32_t imageIndex, VkSemaphore waitSemaphore); // 呈现交换链图像

private:
	VkInstance instance = VK_NULL_HANDLE; // Vulkan 实例
	VkSurfaceKHR surface = VK_NULL_HANDLE; // Vulkan 表面
	VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
	VkDevice device = VK_NULL_HANDLE;

	VkQueue graphicsQueue = VK_NULL_HANDLE;
	VkQueue computeQueue = VK_NULL_HANDLE;
	VkQueue presentQueue = VK_NULL_HANDLE;

	uint32_t graphicsQueueFamilyIndex = 0;
	uint32_t computeQueueFamilyIndex = 0;
	uint32_t presentQueueFamilyIndex = 0;

	VmaAllocator allocator = VK_NULL_HANDLE;

	VkSwapchainKHR swapchain = VK_NULL_HANDLE;
	VkExtent2D swapchainExtent{};
	VkFormat swapchainImageFormat = VK_FORMAT_UNDEFINED;
	std::vector<VkImage> swapchainImages;
	std::vector<VkImageView> swapchainImageViews;

	GLFWwindow* windowHandle = nullptr;
};

