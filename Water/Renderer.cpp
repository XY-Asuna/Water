#include "Renderer.h"

#include <stdexcept>

void Renderer::init(VulkanContext& context)
{
	if (context.getDevice() == VK_NULL_HANDLE)
	{
		throw std::runtime_error("renderer init failed: VulkanContext is not initialized");
	}

	if (vulkanContext != nullptr && vulkanContext != &context)
	{
		throw std::runtime_error("renderer is already initialized with another VulkanContext");
	}

	vulkanContext = &context;
}

void Renderer::cleanup()
{
	if (vulkanContext == nullptr)
	{
		return;
	}

	const VkDevice device = vulkanContext->getDevice();
	if (device != VK_NULL_HANDLE)
	{
		(void)vkDeviceWaitIdle(device);
	}

	vulkanContext = nullptr;
}

void Renderer::draw(
	VkQueue graphicsQueue,
	VkBuffer particleBuffer,
	VkSemaphore simulationSemaphore,
	uint64_t waitValue,
	uint32_t imageIndex)
{
	if (vulkanContext == nullptr)
	{
		throw std::runtime_error("renderer is not initialized");
	}

	const VkDevice device = vulkanContext->getDevice();
	if (device == VK_NULL_HANDLE)
	{
		throw std::runtime_error("renderer draw failed: Vulkan device is null");
	}

	if (graphicsQueue == VK_NULL_HANDLE)
	{
		throw std::runtime_error("graphics queue is null");
	}

	if (graphicsQueue != vulkanContext->getGraphicsQueue())
	{
		throw std::runtime_error("graphics queue does not match renderer VulkanContext");
	}

	if (particleBuffer == VK_NULL_HANDLE)
	{
		throw std::runtime_error("particle buffer is null");
	}

	if (simulationSemaphore == VK_NULL_HANDLE)
	{
		throw std::runtime_error("simulation semaphore is null");
	}

	const auto& swapchainImages = vulkanContext->getSwapchainImages();
	if (swapchainImages.empty())
	{
		throw std::runtime_error("swapchain images are not available");
	}

	if (imageIndex >= swapchainImages.size())
	{
		throw std::out_of_range("image index is out of swapchain image range");
	}

	VkSemaphoreWaitInfo waitInfo{};
	waitInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
	waitInfo.semaphoreCount = 1;
	waitInfo.pSemaphores = &simulationSemaphore;
	waitInfo.pValues = &waitValue;

	const VkResult waitResult = vkWaitSemaphores(device, &waitInfo, UINT64_MAX);
	if (waitResult != VK_SUCCESS)
	{
		throw std::runtime_error("failed to wait for simulation timeline semaphore");
	}
}
