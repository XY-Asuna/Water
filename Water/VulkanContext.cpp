#define VMA_IMPLEMENTATION
#include <vk_mem_alloc.h>
#include "VulkanContext.h"

#include <algorithm>
#include <optional>
#include <set>
#include <stdexcept>

namespace
{
	struct QueueFamilyIndices
	{
		std::optional<uint32_t> graphics;
		std::optional<uint32_t> compute;
		std::optional<uint32_t> present;

		bool isComplete() const
		{
			return graphics.has_value() && compute.has_value() && present.has_value();
		}
	};

	QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device, VkSurfaceKHR surface)
	{
		QueueFamilyIndices indices;
		uint32_t queueFamilyCount = 0;
		vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);
		std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
		vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

		for (uint32_t i = 0; i < queueFamilyCount; ++i)
		{
			if ((queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && !indices.graphics.has_value())
			{
				indices.graphics = i;
			}
			if ((queueFamilies[i].queueFlags & VK_QUEUE_COMPUTE_BIT) && !indices.compute.has_value())
			{
				indices.compute = i;
			}

			VkBool32 presentSupport = VK_FALSE;
			vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupport);
			if (presentSupport && !indices.present.has_value())
			{
				indices.present = i;
			}
		}

		if (!indices.compute.has_value() && indices.graphics.has_value())
		{
			indices.compute = indices.graphics;
		}

		return indices;
	}

	VkSurfaceFormatKHR chooseSurfaceFormat(const std::vector<VkSurfaceFormatKHR>& formats)
	{
		for (const auto& format : formats)
		{
			if (format.format == VK_FORMAT_B8G8R8A8_UNORM && format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
			{
				return format;
			}
		}
		return formats.front();
	}

	VkPresentModeKHR choosePresentMode(const std::vector<VkPresentModeKHR>& presentModes)
	{
		for (const auto presentMode : presentModes)
		{
			if (presentMode == VK_PRESENT_MODE_MAILBOX_KHR)
			{
				return presentMode;
			}
		}
		return VK_PRESENT_MODE_FIFO_KHR;
	}
}

void VulkanContext::init(GLFWwindow* window)
{
	if (window == nullptr)
	{
		throw std::runtime_error("window is null");
	}

	windowHandle = window;

	VkApplicationInfo appInfo{};
	appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	appInfo.pApplicationName = "Water";
	appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
	appInfo.pEngineName = "WaterEngine";
	appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
	appInfo.apiVersion = VK_API_VERSION_1_2;

	uint32_t extensionCount = 0;
	const char** glfwExtensions = glfwGetRequiredInstanceExtensions(&extensionCount);
	if (glfwExtensions == nullptr || extensionCount == 0)
	{
		throw std::runtime_error("failed to get required GLFW instance extensions");
	}

	std::vector<const char*> instanceExtensions(glfwExtensions, glfwExtensions + extensionCount);

	VkInstanceCreateInfo instanceCreateInfo{};
	instanceCreateInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	instanceCreateInfo.pApplicationInfo = &appInfo;
	instanceCreateInfo.enabledExtensionCount = static_cast<uint32_t>(instanceExtensions.size());
	instanceCreateInfo.ppEnabledExtensionNames = instanceExtensions.data();

	if (vkCreateInstance(&instanceCreateInfo, nullptr, &instance) != VK_SUCCESS)
	{
		throw std::runtime_error("failed to create Vulkan instance");
	}

	if (glfwCreateWindowSurface(instance, windowHandle, nullptr, &surface) != VK_SUCCESS)
	{
		cleanup();
		throw std::runtime_error("failed to create window surface");
	}

	uint32_t physicalDeviceCount = 0;
	vkEnumeratePhysicalDevices(instance, &physicalDeviceCount, nullptr);
	if (physicalDeviceCount == 0)
	{
		cleanup();
		throw std::runtime_error("failed to find Vulkan physical device");
	}

	std::vector<VkPhysicalDevice> devices(physicalDeviceCount);
	vkEnumeratePhysicalDevices(instance, &physicalDeviceCount, devices.data());

	QueueFamilyIndices selectedIndices;
	for (const auto& candidate : devices)
	{
		const auto indices = findQueueFamilies(candidate, surface);
		if (indices.isComplete())
		{
			physicalDevice = candidate;
			selectedIndices = indices;
			break;
		}
	}

	if (physicalDevice == VK_NULL_HANDLE)
	{
		cleanup();
		throw std::runtime_error("failed to find suitable queue families");
	}

	graphicsQueueFamilyIndex = selectedIndices.graphics.value();
	computeQueueFamilyIndex = selectedIndices.compute.value();
	presentQueueFamilyIndex = selectedIndices.present.value();

	const float queuePriority = 1.0f;
	std::set<uint32_t> uniqueQueueFamilies = { graphicsQueueFamilyIndex, computeQueueFamilyIndex, presentQueueFamilyIndex };
	std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
	queueCreateInfos.reserve(uniqueQueueFamilies.size());
	for (uint32_t familyIndex : uniqueQueueFamilies)
	{
		VkDeviceQueueCreateInfo queueCreateInfo{};
		queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
		queueCreateInfo.queueFamilyIndex = familyIndex;
		queueCreateInfo.queueCount = 1;
		queueCreateInfo.pQueuePriorities = &queuePriority;
		queueCreateInfos.push_back(queueCreateInfo);
	}

	const std::vector<const char*> deviceExtensions = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };

	VkPhysicalDeviceVulkan12Features vulkan12Features{};
	vulkan12Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
	vulkan12Features.timelineSemaphore = VK_TRUE;
	vulkan12Features.bufferDeviceAddress = VK_TRUE;

	VkDeviceCreateInfo deviceCreateInfo{};
	deviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	deviceCreateInfo.pNext = &vulkan12Features;
	deviceCreateInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size());
	deviceCreateInfo.pQueueCreateInfos = queueCreateInfos.data();
	deviceCreateInfo.enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size());
	deviceCreateInfo.ppEnabledExtensionNames = deviceExtensions.data();

	if (vkCreateDevice(physicalDevice, &deviceCreateInfo, nullptr, &device) != VK_SUCCESS)
	{
		cleanup();
		throw std::runtime_error("failed to create logical device");
	}

	vkGetDeviceQueue(device, graphicsQueueFamilyIndex, 0, &graphicsQueue);
	vkGetDeviceQueue(device, computeQueueFamilyIndex, 0, &computeQueue);
	vkGetDeviceQueue(device, presentQueueFamilyIndex, 0, &presentQueue);

	VmaAllocatorCreateInfo allocatorCreateInfo{};
	allocatorCreateInfo.instance = instance;
	allocatorCreateInfo.physicalDevice = physicalDevice;
	allocatorCreateInfo.device = device;
	allocatorCreateInfo.flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;
	//allocatorCreateInfo.vulkanApiVersion = VK_API_VERSION_1_2;
	allocatorCreateInfo.vulkanApiVersion = 0 ;
	if (vmaCreateAllocator(&allocatorCreateInfo, &allocator) != VK_SUCCESS)
	{
		cleanup();
		throw std::runtime_error("failed to create VMA allocator");
	}

	VkSurfaceCapabilitiesKHR capabilities{};
	vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &capabilities);

	uint32_t formatCount = 0;
	vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, nullptr);
	if (formatCount == 0)
	{
		cleanup();
		throw std::runtime_error("surface has no supported formats");
	}
	std::vector<VkSurfaceFormatKHR> formats(formatCount);
	vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, formats.data());

	uint32_t presentModeCount = 0;
	vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &presentModeCount, nullptr);
	if (presentModeCount == 0)
	{
		cleanup();
		throw std::runtime_error("surface has no present modes");
	}
	std::vector<VkPresentModeKHR> presentModes(presentModeCount);
	vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &presentModeCount, presentModes.data());

	const VkSurfaceFormatKHR selectedFormat = chooseSurfaceFormat(formats);
	const VkPresentModeKHR selectedPresentMode = choosePresentMode(presentModes);

	if (capabilities.currentExtent.width != UINT32_MAX)
	{
		swapchainExtent = capabilities.currentExtent;
	}
	else
	{
		int width = 0;
		int height = 0;
		glfwGetFramebufferSize(windowHandle, &width, &height);

		swapchainExtent.width = std::clamp(static_cast<uint32_t>(width), capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
		swapchainExtent.height = std::clamp(static_cast<uint32_t>(height), capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
	}

	uint32_t imageCount = capabilities.minImageCount + 1;
	if (capabilities.maxImageCount > 0 && imageCount > capabilities.maxImageCount)
	{
		imageCount = capabilities.maxImageCount;
	}

	VkSwapchainCreateInfoKHR swapchainCreateInfo{};
	swapchainCreateInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
	swapchainCreateInfo.surface = surface;
	swapchainCreateInfo.minImageCount = imageCount;
	swapchainCreateInfo.imageFormat = selectedFormat.format;
	swapchainCreateInfo.imageColorSpace = selectedFormat.colorSpace;
	swapchainCreateInfo.imageExtent = swapchainExtent;
	swapchainCreateInfo.imageArrayLayers = 1;
	swapchainCreateInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

	const uint32_t familyIndices[] = { graphicsQueueFamilyIndex, presentQueueFamilyIndex };
	if (graphicsQueueFamilyIndex != presentQueueFamilyIndex)
	{
		swapchainCreateInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
		swapchainCreateInfo.queueFamilyIndexCount = 2;
		swapchainCreateInfo.pQueueFamilyIndices = familyIndices;
	}
	else
	{
		swapchainCreateInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	}

	swapchainCreateInfo.preTransform = capabilities.currentTransform;
	swapchainCreateInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	swapchainCreateInfo.presentMode = selectedPresentMode;
	swapchainCreateInfo.clipped = VK_TRUE;
	swapchainCreateInfo.oldSwapchain = VK_NULL_HANDLE;

	if (vkCreateSwapchainKHR(device, &swapchainCreateInfo, nullptr, &swapchain) != VK_SUCCESS)
	{
		cleanup();
		throw std::runtime_error("failed to create swapchain");
	}

	swapchainImageFormat = selectedFormat.format;

	uint32_t swapchainImageCount = 0;
	vkGetSwapchainImagesKHR(device, swapchain, &swapchainImageCount, nullptr);
	swapchainImages.resize(swapchainImageCount);
	vkGetSwapchainImagesKHR(device, swapchain, &swapchainImageCount, swapchainImages.data());

	swapchainImageViews.clear();
	swapchainImageViews.reserve(swapchainImages.size());
	for (VkImage image : swapchainImages)
	{
		VkImageViewCreateInfo imageViewCreateInfo{};
		imageViewCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
		imageViewCreateInfo.image = image;
		imageViewCreateInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
		imageViewCreateInfo.format = swapchainImageFormat;
		imageViewCreateInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
		imageViewCreateInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
		imageViewCreateInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
		imageViewCreateInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
		imageViewCreateInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		imageViewCreateInfo.subresourceRange.baseMipLevel = 0;
		imageViewCreateInfo.subresourceRange.levelCount = 1;
		imageViewCreateInfo.subresourceRange.baseArrayLayer = 0;
		imageViewCreateInfo.subresourceRange.layerCount = 1;

		VkImageView imageView = VK_NULL_HANDLE;
		if (vkCreateImageView(device, &imageViewCreateInfo, nullptr, &imageView) != VK_SUCCESS)
		{
			cleanup();
			throw std::runtime_error("failed to create swapchain image view");
		}
		swapchainImageViews.push_back(imageView);
	}
}

void VulkanContext::cleanup()
{
	if (device != VK_NULL_HANDLE)
	{
		vkDeviceWaitIdle(device);
	}

	for (VkImageView imageView : swapchainImageViews)
	{
		if (imageView != VK_NULL_HANDLE)
		{
			vkDestroyImageView(device, imageView, nullptr);
		}
	}
	swapchainImageViews.clear();
	swapchainImages.clear();

	if (swapchain != VK_NULL_HANDLE)
	{
		vkDestroySwapchainKHR(device, swapchain, nullptr);
		swapchain = VK_NULL_HANDLE;
	}

	if (allocator != VK_NULL_HANDLE)
	{
		vmaDestroyAllocator(allocator);
		allocator = VK_NULL_HANDLE;
	}

	if (device != VK_NULL_HANDLE)
	{
		vkDestroyDevice(device, nullptr);
		device = VK_NULL_HANDLE;
	}

	if (surface != VK_NULL_HANDLE)
	{
		vkDestroySurfaceKHR(instance, surface, nullptr);
		surface = VK_NULL_HANDLE;
	}

	if (instance != VK_NULL_HANDLE)
	{
		vkDestroyInstance(instance, nullptr);
		instance = VK_NULL_HANDLE;
	}

	physicalDevice = VK_NULL_HANDLE;
	graphicsQueue = VK_NULL_HANDLE;
	computeQueue = VK_NULL_HANDLE;
	presentQueue = VK_NULL_HANDLE;
	graphicsQueueFamilyIndex = 0;
	computeQueueFamilyIndex = 0;
	presentQueueFamilyIndex = 0;
	swapchainExtent = {};
	swapchainImageFormat = VK_FORMAT_UNDEFINED;
	windowHandle = nullptr;
}

VkInstance VulkanContext::getInstance() const
{
	return instance;
}

VkPhysicalDevice VulkanContext::getPhysicalDevice() const
{
	return physicalDevice;
}

VkDevice VulkanContext::getDevice() const
{
	return device;
}

VkQueue VulkanContext::getGraphicsQueue() const
{
	return graphicsQueue;
}

VkQueue VulkanContext::getComputeQueue() const
{
	return computeQueue;
}

uint32_t VulkanContext::getGraphicsQueueFamilyIndex() const
{
	return graphicsQueueFamilyIndex;
}

uint32_t VulkanContext::getComputeQueueFamilyIndex() const
{
	return computeQueueFamilyIndex;
}

VmaAllocator VulkanContext::getVmaAllocator() const
{
	return allocator;
}

VkSwapchainKHR VulkanContext::getSwapchain() const
{
	return swapchain;
}

VkExtent2D VulkanContext::getSwapchainExtent() const
{
	return swapchainExtent;
}

VkFormat VulkanContext::getSwapchainImageFormat() const
{
	return swapchainImageFormat;
}

const std::vector<VkImage>& VulkanContext::getSwapchainImages() const
{
	return swapchainImages;
}

const std::vector<VkImageView>& VulkanContext::getSwapchainImageViews() const
{
	return swapchainImageViews;
}

VkCommandBuffer VulkanContext::createCommandBuffer(VkCommandPool commandPool, bool begin)
{
	VkCommandBufferAllocateInfo allocInfo{};
	allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	allocInfo.commandPool = commandPool;
	allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	allocInfo.commandBufferCount = 1;

	VkCommandBuffer cmdBuffer = VK_NULL_HANDLE;
	if (vkAllocateCommandBuffers(device, &allocInfo, &cmdBuffer) != VK_SUCCESS)
	{
		throw std::runtime_error("failed to allocate command buffer");
	}

	if (begin)
	{
		VkCommandBufferBeginInfo beginInfo{};
		beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
		beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
		if (vkBeginCommandBuffer(cmdBuffer, &beginInfo) != VK_SUCCESS)
		{
			vkFreeCommandBuffers(device, commandPool, 1, &cmdBuffer);
			throw std::runtime_error("failed to begin command buffer");
		}
	}

	return cmdBuffer;
}

void VulkanContext::submitCommandBuffer(VkQueue queue, VkCommandBuffer cmdBuffer, VkSemaphore waitSemaphore, VkPipelineStageFlags waitStage, VkSemaphore signalSemaphore, VkFence fence)
{
	VkSubmitInfo submitInfo{};
	submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submitInfo.commandBufferCount = 1;
	submitInfo.pCommandBuffers = &cmdBuffer;

	if (waitSemaphore != VK_NULL_HANDLE)
	{
		submitInfo.waitSemaphoreCount = 1;
		submitInfo.pWaitSemaphores = &waitSemaphore;
		submitInfo.pWaitDstStageMask = &waitStage;
	}

	if (signalSemaphore != VK_NULL_HANDLE)
	{
		submitInfo.signalSemaphoreCount = 1;
		submitInfo.pSignalSemaphores = &signalSemaphore;
	}

	if (vkQueueSubmit(queue, 1, &submitInfo, fence) != VK_SUCCESS)
	{
		throw std::runtime_error("failed to submit command buffer");
	}
}

VkSemaphore VulkanContext::createTimelineSemaphore(uint64_t initialValue)
{
	VkSemaphoreTypeCreateInfo typeCreateInfo{};
	typeCreateInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
	typeCreateInfo.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
	typeCreateInfo.initialValue = initialValue;

	VkSemaphoreCreateInfo createInfo{};
	createInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
	createInfo.pNext = &typeCreateInfo;

	VkSemaphore semaphore = VK_NULL_HANDLE;
	if (vkCreateSemaphore(device, &createInfo, nullptr, &semaphore) != VK_SUCCESS)
	{
		throw std::runtime_error("failed to create timeline semaphore");
	}

	return semaphore;
}

VkResult VulkanContext::acquireNextImage(uint64_t timeout, VkSemaphore signalSemaphore, uint32_t* imageIndex)
{
	return vkAcquireNextImageKHR(device, swapchain, timeout, signalSemaphore, VK_NULL_HANDLE, imageIndex);
}

VkResult VulkanContext::present(uint32_t imageIndex, VkSemaphore waitSemaphore)
{
	VkPresentInfoKHR presentInfo{};
	presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
	presentInfo.swapchainCount = 1;
	presentInfo.pSwapchains = &swapchain;
	presentInfo.pImageIndices = &imageIndex;

	if (waitSemaphore != VK_NULL_HANDLE)
	{
		presentInfo.waitSemaphoreCount = 1;
		presentInfo.pWaitSemaphores = &waitSemaphore;
	}

	return vkQueuePresentKHR(presentQueue, &presentInfo);
}