#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <vk_mem_alloc.h>
#include <iostream>
#include <stdexcept>
#include <windows.h>
#include "VulkanContext.h"
#include "Renderer.h"
#include "Simulation.h"

static int RunApp()
{
	
		if (glfwInit() == GLFW_FALSE)
		{
			throw std::runtime_error("failed to initialize GLFW");
		}

		glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
		GLFWwindow* mainWindow = glfwCreateWindow(1920, 1080, "Water", nullptr, nullptr);
		if (mainWindow == nullptr)
		{
			glfwTerminate();
			throw std::runtime_error("failed to create GLFW window");
		}

		VulkanContext vkContext;
		vkContext.init(mainWindow);

		Renderer renderer;
		renderer.init(vkContext);

		Simulation simulation;
		const uint32_t numParticles = 1000000;
		simulation.init(&vkContext, numParticles);

		const VkDevice device = vkContext.getDevice();
		const VkSemaphore simulationTimelineSemaphore = vkContext.createTimelineSemaphore(0);

		VkSemaphoreCreateInfo binarySemaphoreCreateInfo{};
		binarySemaphoreCreateInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
		VkSemaphore imageAvailableSemaphore = VK_NULL_HANDLE;
		if (vkCreateSemaphore(device, &binarySemaphoreCreateInfo, nullptr, &imageAvailableSemaphore) != VK_SUCCESS)
		{
			renderer.cleanup();
			simulation.cleanup();
			vkContext.cleanup();
			glfwDestroyWindow(mainWindow);
			glfwTerminate();
			throw std::runtime_error("failed to create image available semaphore");
		}

		uint64_t simulationStep = 0;
		while (!glfwWindowShouldClose(mainWindow))
		{
			glfwPollEvents();

			uint32_t imageIndex = 0;
			const VkResult acquireResult = vkContext.acquireNextImage(UINT64_MAX, imageAvailableSemaphore, &imageIndex);
			if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR)
			{
				continue;
			}
			if (acquireResult != VK_SUCCESS && acquireResult != VK_SUBOPTIMAL_KHR)
			{
				throw std::runtime_error("failed to acquire next swapchain image");
			}

			++simulationStep;
			simulation.update(vkContext.getComputeQueue(), simulationTimelineSemaphore, simulationStep);
			renderer.draw(
				vkContext.getGraphicsQueue(),
				simulation.getParticleBuffer(),
				simulationTimelineSemaphore,
				simulationStep,
				imageIndex);

			const VkResult presentResult = vkContext.present(imageIndex, renderer.getRenderFinishedSemaphore());
			if (presentResult == VK_ERROR_OUT_OF_DATE_KHR)
			{
				continue;
			}
			if (presentResult != VK_SUCCESS && presentResult != VK_SUBOPTIMAL_KHR)
			{
				throw std::runtime_error("failed to present swapchain image");
			}
		}

		vkDestroySemaphore(device, imageAvailableSemaphore, nullptr);
		vkDestroySemaphore(device, simulationTimelineSemaphore, nullptr);
		renderer.cleanup();
		simulation.cleanup();
		vkContext.cleanup();
		glfwDestroyWindow(mainWindow);
		glfwTerminate();

		return 0;
}

int main()
{
	return RunApp();
}

int WINAPI WinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance, _In_ LPSTR lpCmdLine, _In_ int nCmdShow)
{
	(void)hInstance;
	(void)hPrevInstance;
	(void)lpCmdLine;
	(void)nCmdShow;

	return RunApp();
}