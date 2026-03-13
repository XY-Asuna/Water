#include "Simulation.h"

#include <vk_mem_alloc.h>

#include <stdexcept>

Simulation::~Simulation()
{
	cleanup();
}

void Simulation::init(VulkanContext* vkCtxParam, uint32_t numParticlesParam)
{
	if (vkCtxParam == nullptr)
	{
		throw std::runtime_error("simulation init failed: VulkanContext is null");
	}

	if (numParticlesParam == 0)
	{
		throw std::runtime_error("simulation init failed: numParticles is 0");
	}

	if (initialized)
	{
		throw std::runtime_error("simulation is already initialized");
	}

	if (vkCtxParam->getDevice() == VK_NULL_HANDLE || vkCtxParam->getVmaAllocator() == VK_NULL_HANDLE)
	{
		throw std::runtime_error("simulation init failed: VulkanContext is not initialized");
	}

	vkCtx = vkCtxParam;
	numParticles = numParticlesParam;
	currentStep = 0;

	constexpr VkDeviceSize kParticleStride = sizeof(float) * 8;
	particleBufferSize = static_cast<VkDeviceSize>(numParticles) * kParticleStride;

	try
	{
		VkBufferCreateInfo bufferCreateInfo{};
		bufferCreateInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
		bufferCreateInfo.size = particleBufferSize;
		bufferCreateInfo.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
			VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
			VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
			VK_BUFFER_USAGE_TRANSFER_DST_BIT |
			VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
		bufferCreateInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

		VmaAllocationCreateInfo allocCreateInfo{};
		allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO;
		allocCreateInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;

		if (vmaCreateBuffer(
			vkCtx->getVmaAllocator(),
			&bufferCreateInfo,
			&allocCreateInfo,
			&particleBuffer,
			&particleAllocation,
			nullptr) != VK_SUCCESS)
		{
			throw std::runtime_error("failed to create simulation particle buffer");
		}

		VkBufferDeviceAddressInfo addressInfo{};
		addressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
		addressInfo.buffer = particleBuffer;
		particleBufferAddress = vkGetBufferDeviceAddress(vkCtx->getDevice(), &addressInfo);

		VkCommandPoolCreateInfo commandPoolCreateInfo{};
		commandPoolCreateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
		commandPoolCreateInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
		commandPoolCreateInfo.queueFamilyIndex = vkCtx->getComputeQueueFamilyIndex();

		if (vkCreateCommandPool(vkCtx->getDevice(), &commandPoolCreateInfo, nullptr, &computeCommandPool) != VK_SUCCESS)
		{
			throw std::runtime_error("failed to create simulation command pool");
		}

		VkCommandBufferAllocateInfo allocInfo{};
		allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
		allocInfo.commandPool = computeCommandPool;
		allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
		allocInfo.commandBufferCount = 1;

		if (vkAllocateCommandBuffers(vkCtx->getDevice(), &allocInfo, &computeCommandBuffer) != VK_SUCCESS)
		{
			throw std::runtime_error("failed to allocate simulation command buffer");
		}
	}
	catch (...)
	{
		cleanup();
		throw;
	}

	initialized = true;
}

void Simulation::cleanup()
{
	if (vkCtx != nullptr && vkCtx->getDevice() != VK_NULL_HANDLE)
	{
		(void)vkDeviceWaitIdle(vkCtx->getDevice());
	}

	if (mappedPtr != nullptr && vkCtx != nullptr && particleAllocation != VK_NULL_HANDLE)
	{
		vmaUnmapMemory(vkCtx->getVmaAllocator(), particleAllocation);
		mappedPtr = nullptr;
	}

	if (computeCommandPool != VK_NULL_HANDLE && vkCtx != nullptr)
	{
		vkDestroyCommandPool(vkCtx->getDevice(), computeCommandPool, nullptr);
		computeCommandPool = VK_NULL_HANDLE;
		computeCommandBuffer = VK_NULL_HANDLE;
	}

	if (particleBuffer != VK_NULL_HANDLE && vkCtx != nullptr)
	{
		vmaDestroyBuffer(vkCtx->getVmaAllocator(), particleBuffer, particleAllocation);
		particleBuffer = VK_NULL_HANDLE;
		particleAllocation = VK_NULL_HANDLE;
		particleBufferAddress = 0;
	}

	numParticles = 0;
	particleBufferSize = 0;
	currentStep = 0;
	initialized = false;
	vkCtx = nullptr;
}

void Simulation::update(VkQueue computeQueueParam, VkSemaphore signalSemaphore, uint64_t signalValue)
{
	if (!initialized || vkCtx == nullptr)
	{
		throw std::runtime_error("simulation is not initialized");
	}

	if (computeQueueParam == VK_NULL_HANDLE)
	{
		throw std::runtime_error("compute queue is null");
	}

	if (computeQueueParam != vkCtx->getComputeQueue())
	{
		throw std::runtime_error("compute queue does not match VulkanContext compute queue");
	}

	if (signalSemaphore == VK_NULL_HANDLE)
	{
		throw std::runtime_error("signal semaphore is null");
	}

	if (signalValue <= currentStep)
	{
		throw std::runtime_error("signalValue must be greater than current simulation step");
	}

	if (computeCommandBuffer == VK_NULL_HANDLE)
	{
		throw std::runtime_error("simulation command buffer is null");
	}

	if (vkResetCommandBuffer(computeCommandBuffer, 0) != VK_SUCCESS)
	{
		throw std::runtime_error("failed to reset simulation command buffer");
	}

	VkCommandBufferBeginInfo beginInfo{};
	beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	if (vkBeginCommandBuffer(computeCommandBuffer, &beginInfo) != VK_SUCCESS)
	{
		throw std::runtime_error("failed to begin simulation command buffer");
	}

	if (vkEndCommandBuffer(computeCommandBuffer) != VK_SUCCESS)
	{
		throw std::runtime_error("failed to end simulation command buffer");
	}

	VkTimelineSemaphoreSubmitInfo timelineInfo{};
	timelineInfo.sType = VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO;
	timelineInfo.signalSemaphoreValueCount = 1;
	timelineInfo.pSignalSemaphoreValues = &signalValue;

	VkSubmitInfo submitInfo{};
	submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submitInfo.pNext = &timelineInfo;
	submitInfo.commandBufferCount = 1;
	submitInfo.pCommandBuffers = &computeCommandBuffer;
	submitInfo.signalSemaphoreCount = 1;
	submitInfo.pSignalSemaphores = &signalSemaphore;

	if (vkQueueSubmit(computeQueueParam, 1, &submitInfo, VK_NULL_HANDLE) != VK_SUCCESS)
	{
		throw std::runtime_error("failed to submit simulation command buffer");
	}

	currentStep = signalValue;
}

VkBuffer Simulation::getParticleBuffer() const
{
	return particleBuffer;
}

VkDeviceAddress Simulation::getParticleBufferAddress() const
{
	return particleBufferAddress;
}

uint64_t Simulation::getCurrentStep() const
{
	return currentStep;
}

void* Simulation::mapParticleBuffer()
{
	if (!initialized || vkCtx == nullptr || particleAllocation == VK_NULL_HANDLE)
	{
		throw std::runtime_error("simulation is not initialized");
	}

	if (mappedPtr == nullptr)
	{
		if (vmaMapMemory(vkCtx->getVmaAllocator(), particleAllocation, &mappedPtr) != VK_SUCCESS)
		{
			throw std::runtime_error("failed to map particle buffer");
		}
	}

	return mappedPtr;
}

void Simulation::unmapParticleBuffer()
{
	if (mappedPtr != nullptr && vkCtx != nullptr && particleAllocation != VK_NULL_HANDLE)
	{
		vmaUnmapMemory(vkCtx->getVmaAllocator(), particleAllocation);
		mappedPtr = nullptr;
	}
}
