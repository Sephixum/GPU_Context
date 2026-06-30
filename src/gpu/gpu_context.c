#include "gpu_context.h"
#include "base/base_arena.h"
#include "base/base_core.h"
#include "base/base_typedefs.h"
#include "vendor.h"
#include <GLFW/glfw3.h>
#include <stdlib.h>
#include <vulkan/vk_enum_string_helper.h>
#include <vulkan/vulkan_core.h>

internal B32 const enable_validation_layers =
#if BUILD_DEBUG
	1
#else
	0
#endif
	;

internal char const* instance_layers[] = {"VK_LAYER_KHRONOS_validation"};

typedef struct ExtArray ExtArray;
struct ExtArray
{
	char const** exts;
	U32			 count;
};

internal VKAPI_ATTR VkBool32 VKAPI_CALL
GPU_VulkanDebugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT		message_severity,
						VkDebugUtilsMessageTypeFlagsEXT				message_type,
						VkDebugUtilsMessengerCallbackDataEXT const* pCallbackData,
						void*										pUserData)
{
	switch (message_severity)
	{
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT:
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT:
	{
		YALOG_INFO_F(Stringify(VK_VALIDATION) "%s", pCallbackData->pMessage);
		return VK_FALSE;
	}

	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT:
	{
		YALOG_WARN_F(Stringify(VK_VALIDATION) " %s", pCallbackData->pMessage);
		return VK_FALSE;
	}
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT:
	{
		YALOG_ERROR_F(Stringify(VK_VALIDATION) "%s", pCallbackData->pMessage);
		return VK_FALSE;
	}
	default:
		YALOG_INFO_F(Stringify(VK_VALIDATION) "%s", pCallbackData->pMessage);
		return VK_FALSE;
	}
}

internal ExtArray GPU_GetRequiredInstanceExtensions(Arena* arena)
{
	ExtArray array = {0};

	{
		U32			 glfw_ext_count = 0;
		char const** glfw_ext_strs	= 0;
		glfw_ext_strs				= glfwGetRequiredInstanceExtensions(&glfw_ext_count);

		if (enable_validation_layers)
		{
			YALOG_INFO("Enabling " Stringify(VK_EXT_DEBUG_UTILS_EXTENSION_NAME));
			array.count = glfw_ext_count + 1;
			array.exts	= ArenaPushArray(arena, char const*, array.count);
			for (U64 i = 0; i < array.count; ++i)
			{
				array.exts[i] = glfw_ext_strs[i];
			}

			array.exts[array.count - 1] = VK_EXT_DEBUG_UTILS_EXTENSION_NAME;
		}
		else
		{
			array.count = glfw_ext_count;
			array.exts	= ArenaPushArray(arena, char const*, array.count);
			for (U64 i = 0; i < array.count; ++i)
			{
				array.exts[i] = glfw_ext_strs[i];
			}
		}
	}

	return array;
}

internal void GPU_CreateDebugMessenger(GPU_Context* ctx)
{
	S32 sevrty = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
				 VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;

	S32 tpe = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
			  VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;

	VkDebugUtilsMessengerCreateInfoEXT create_info = {0};
	create_info.sType							   = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
	create_info.messageSeverity					   = sevrty;
	create_info.messageType						   = tpe;
	create_info.pfnUserCallback					   = GPU_VulkanDebugCallback;
	create_info.pUserData						   = 0;

	VkResult res = vkCreateDebugUtilsMessengerEXT(ctx->instance, &create_info, 0, &ctx->debug_messenger);
	if (res != VK_SUCCESS)
	{
		YALOG_FATAL_F("vkCreateDebugUtilsMessengerEXT -> %s", string_VkResult(res));
		abort();
	}
}

internal void GPU_CreateInstance(GPU_Context* gpu)
{
	Temp temp = ArenaTempBegin(gpu->arena);

	VkApplicationInfo app_i	 = {0};
	app_i.sType				 = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	app_i.pApplicationName	 = "GLINT";
	app_i.applicationVersion = VK_MAKE_VERSION(0, 0, 1);
	app_i.pEngineName		 = "GLINT ENGINE";
	app_i.engineVersion		 = VK_MAKE_VERSION(0, 0, 1);
	app_i.apiVersion		 = VK_API_VERSION_1_3;

	ExtArray required_extensions = GPU_GetRequiredInstanceExtensions(temp.arena);

	VkInstanceCreateInfo inst_i	   = {0};
	inst_i.sType				   = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	inst_i.pApplicationInfo		   = &app_i;
	inst_i.enabledExtensionCount   = required_extensions.count;
	inst_i.ppEnabledExtensionNames = required_extensions.exts;
	if (enable_validation_layers)
	{
		inst_i.enabledLayerCount   = ArrayCount(instance_layers);
		inst_i.ppEnabledLayerNames = instance_layers;
	}

	VkResult res = vkCreateInstance(&inst_i, 0, &gpu->instance);
	if (res != VK_SUCCESS)
	{
		YALOG_FATAL_F("vkCreateInstance -> %s", string_VkResult(res));
		abort();
	}

	ArenaTempEnd(temp);
}

internal void GPU_CreateSurface(GPU_Context* gpu)
{
	VkResult res = glfwCreateWindowSurface(gpu->instance, gpu->window, 0, &gpu->surface);
	if (res != VK_SUCCESS)
	{
		YALOG_FATAL_F("glfwCreateWindowSurface -> %s", string_VkResult(res));
		abort();
	}
}

internal void GPU_FindQueueFamilies(GPU_Context* gpu, VkPhysicalDevice dev)
{
	Temp temp = ArenaTempBegin(gpu->arena);

	U32 count = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(dev, &count, 0);
	VkQueueFamilyProperties* props = ArenaPushArray(temp.arena, VkQueueFamilyProperties, count);
	vkGetPhysicalDeviceQueueFamilyProperties(dev, &count, props);

	gpu->graphics_q = (GPU_Queue){.queue = VK_NULL_HANDLE, .family = max_U32};
	gpu->present_q	= (GPU_Queue){.queue = VK_NULL_HANDLE, .family = max_U32};
	gpu->transfer_q = (GPU_Queue){.queue = VK_NULL_HANDLE, .family = max_U32};

	for (U32 i = 0; i < count; i++)
	{
		// graphics
		if (gpu->graphics_q.family == max_U32 && props[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)
		{
			gpu->graphics_q.family = i;
		}

		// dedicated transfer (no graphics bit — prefer this)
		if (props[i].queueFlags & VK_QUEUE_TRANSFER_BIT && !(props[i].queueFlags & VK_QUEUE_GRAPHICS_BIT))
		{
			gpu->transfer_q.family = i;
		}

		// present support
		VkBool32 present = 0;
		vkGetPhysicalDeviceSurfaceSupportKHR(dev, i, gpu->surface, &present);
		if (gpu->present_q.family == max_U32 && present)
		{
			gpu->present_q.family = i;
		}
	}

	// fallback — use graphics family for transfer if no dedicated one
	if (gpu->transfer_q.family == max_U32)
	{
		gpu->transfer_q.family = gpu->graphics_q.family;
	}

	ArenaTempEnd(temp);
}

internal B32 GPU_QueueFamiliesComplete(GPU_Context* gpu)
{
	return gpu->graphics_q.family != max_U32 && gpu->present_q.family != max_U32 && gpu->transfer_q.family != max_U32;
}

internal U32 GPU_GetRateDevice(GPU_Context* gpu, VkPhysicalDevice dev, VkPhysicalDeviceProperties const* props)
{
	VkPhysicalDeviceFeatures ftrs = {0};
	vkGetPhysicalDeviceFeatures(dev, &ftrs);

	GPU_FindQueueFamilies(gpu, dev);
	if (!GPU_QueueFamiliesComplete(gpu))
	{
		return 0;
	}

	U32 score = 0;

	if (props->deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
	{
		score += 1000;
	}

	score += props->limits.maxImageDimension2D;

	return score;
}

internal void GPU_SelectPhysicalDevice(GPU_Context* gpu)
{
	Temp temp = ArenaTempBegin(gpu->arena);

	U32				  dev_count = 0;
	VkPhysicalDevice* devs		= 0;

	vkEnumeratePhysicalDevices(gpu->instance, &dev_count, 0);
	Assert(dev_count != 0);

	devs = ArenaPushArray(temp.arena, VkPhysicalDevice, dev_count);
	vkEnumeratePhysicalDevices(gpu->instance, &dev_count, devs);

	VkPhysicalDevice best_dev		= VK_NULL_HANDLE;
	U32				 best_dev_score = 0;

	for (U64 i = 0; i < dev_count; ++i)
	{
		VkPhysicalDeviceProperties props = {0};
		vkGetPhysicalDeviceProperties(devs[i], &props);

		U32 s = GPU_GetRateDevice(gpu, devs[i], &props);

		YALOG_INFO_F("Device '%s-%s' scored %u", props.deviceName, string_VkPhysicalDeviceType(props.deviceType), s);

		if (s > best_dev_score)
		{
			best_dev_score = s;
			best_dev	   = devs[i];
		}
	}

	if (best_dev == VK_NULL_HANDLE)
	{
		YALOG_FATAL("No suitable gpu found");
		abort();
	}

	gpu->physical_device = best_dev;
	GPU_FindQueueFamilies(gpu, best_dev);

	VkPhysicalDeviceProperties props = {0};
	vkGetPhysicalDeviceProperties(best_dev, &props);
	YALOG_INFO_F("Device '%s' selected", props.deviceName);

	ArenaTempEnd(temp);
}

internal void GPU_CreateLogicalDevice(GPU_Context* gpu)
{
	U32 unique[3]	  = {0};
	U32 unique_count  = 0;
	U32 candidates[3] = {
		[0] = gpu->graphics_q.family,
		[1] = gpu->present_q.family,
		[2] = gpu->transfer_q.family,
	};

	for (U64 i = 0; i < ArrayCount(candidates); ++i)
	{
		B32 found = 0;

		for (U64 j = 0; j < unique_count; ++j)
		{
			if (unique[j] == candidates[i])
			{
				found = 1;
				break;
			}
		}

		if (!found)
		{
			unique[unique_count++] = candidates[i];
		}
	}

	F32						prio	   = 1.0f;
	VkDeviceQueueCreateInfo q_infos[3] = {0};

	for (U32 i = 0; i < unique_count; ++i)
	{
		q_infos[i].sType			= VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
		q_infos[i].queueFamilyIndex = unique[i];
		q_infos[i].queueCount		= 1;
		q_infos[i].pQueuePriorities = &prio;
	}

	char const* device_extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};

	VkPhysicalDeviceFeatures ftrs_core = {0};
	ftrs_core.samplerAnisotropy		   = VK_TRUE; // texture quality
	ftrs_core.multiDrawIndirect		   = VK_TRUE; // GPU driven rendering later
	ftrs_core.fillModeNonSolid		   = VK_TRUE; // wireframe debug
	ftrs_core.wideLines				   = VK_TRUE; // debug line thickness
	ftrs_core.depthClamp			   = VK_TRUE; // shadow mapping later

	VkPhysicalDeviceVulkan13Features ftrs13 = {0};
	ftrs13.sType							= VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
	ftrs13.dynamicRendering					= VK_TRUE;
	ftrs13.synchronization2					= VK_TRUE; // cleaner pipeline barriers

	VkPhysicalDeviceVulkan12Features ftrs12 = {0};
	ftrs12.sType							= VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
	ftrs12.bufferDeviceAddress				= VK_TRUE; // GPU pointers, needed later for advanced rendering
	ftrs12.descriptorIndexing				= VK_TRUE; // bindless textures later
	ftrs12.pNext							= &ftrs13;

	VkPhysicalDeviceFeatures2 ftrs2 = {0};
	ftrs2.sType						= VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
	ftrs2.features					= ftrs_core;
	ftrs2.pNext						= &ftrs12;

	VkDeviceCreateInfo dev_i	  = {0};
	dev_i.sType					  = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	dev_i.pNext					  = &ftrs2;
	dev_i.queueCreateInfoCount	  = unique_count;
	dev_i.pQueueCreateInfos		  = q_infos;
	dev_i.pEnabledFeatures		  = 0;
	dev_i.enabledExtensionCount	  = ArrayCount(device_extensions);
	dev_i.ppEnabledExtensionNames = device_extensions;

	VkResult res = vkCreateDevice(gpu->physical_device, &dev_i, 0, &gpu->device);
	if (res != VK_SUCCESS)
	{
		YALOG_FATAL_F("vkCreateDevice -> %s", string_VkResult(res));
		abort();
	}
	volkLoadDevice(gpu->device);

	vkGetDeviceQueue(gpu->device, gpu->graphics_q.family, 0, &gpu->graphics_q.queue);
	vkGetDeviceQueue(gpu->device, gpu->present_q.family, 0, &gpu->present_q.queue);
	vkGetDeviceQueue(gpu->device, gpu->transfer_q.family, 0, &gpu->transfer_q.queue);

	YALOG_INFO("logical device created");
}

internal void GPU_InitVMA(GPU_Context* gpu)
{
	VmaAllocatorCreateInfo alloc_info = {0};
	alloc_info.physicalDevice		  = gpu->physical_device;
	alloc_info.device				  = gpu->device;
	alloc_info.instance				  = gpu->instance;
	alloc_info.vulkanApiVersion		  = VK_API_VERSION_1_3;
	alloc_info.flags				  = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;
	VmaVulkanFunctions vk_funcs		  = {0};
	vmaImportVulkanFunctionsFromVolk(&alloc_info, &vk_funcs);
	alloc_info.pVulkanFunctions = &vk_funcs;

	VkResult res = vmaCreateAllocator(&alloc_info, &gpu->vma_allocator);
	if (res != VK_SUCCESS)
	{
		YALOG_FATAL_F("vmaCreateAllocator -> %s", string_VkResult(res));
		abort();
	}

	YALOG_INFO("VMA initialized");
}

internal void GPU_ContextInit(GPU_Context* gpu, GLFWwindow* window, Arena* arena)
{
	gpu->arena	= arena;
	gpu->window = window;

	volkInitialize();

	GPU_CreateInstance(gpu);
	volkLoadInstance(gpu->instance);
	if (enable_validation_layers)
	{
		GPU_CreateDebugMessenger(gpu);
	}
	GPU_CreateSurface(gpu);
	GPU_SelectPhysicalDevice(gpu);
	GPU_CreateLogicalDevice(gpu);
	GPU_InitVMA(gpu);
	GPU_FrameInit(gpu);
	GPU_CommandsInit(gpu);
}

internal void GPU_ContextShutdown(GPU_Context* gpu)
{
	GPU_CommandsShutdown(gpu);
	GPU_FrameShutdown(gpu);
	vmaDestroyAllocator(gpu->vma_allocator);
	vkDestroyDevice(gpu->device, 0);
	vkDestroySurfaceKHR(gpu->instance, gpu->surface, 0);
	if (enable_validation_layers)
	{
		vkDestroyDebugUtilsMessengerEXT(gpu->instance, gpu->debug_messenger, 0);
	}
	vkDestroyInstance(gpu->instance, 0);
	volkFinalize();
}

internal void GPU_FrameInit(GPU_Context* gpu)
{
	Temp temp = ArenaTempBegin(gpu->arena);

	VkSurfaceCapabilitiesKHR caps = {0};
	vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu->physical_device, gpu->surface, &caps);

	YALOG_INFO_F("swapchain min images: %u", caps.minImageCount);
	YALOG_INFO_F("swapchain max images: %u", caps.maxImageCount);
	YALOG_INFO_F("current extent: %ux%u", caps.currentExtent.width, caps.currentExtent.height);

	U32					fmt_cnt = 0;
	VkSurfaceFormatKHR* fmts	= 0;
	vkGetPhysicalDeviceSurfaceFormatsKHR(gpu->physical_device, gpu->surface, &fmt_cnt, 0);
	fmts = ArenaPushArray(temp.arena, VkSurfaceFormatKHR, fmt_cnt);
	vkGetPhysicalDeviceSurfaceFormatsKHR(gpu->physical_device, gpu->surface, &fmt_cnt, fmts);

	VkSurfaceFormatKHR chosen_fmt = fmts[0];
	for (U64 i = 0; i < fmt_cnt; ++i)
	{
		if (fmts[i].format == VK_FORMAT_B8G8R8A8_SRGB && fmts[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
		{
			chosen_fmt = fmts[i];
			break;
		}
	}

	U32				  pm_cnt = 0;
	VkPresentModeKHR* pms	 = 0;
	vkGetPhysicalDeviceSurfacePresentModesKHR(gpu->physical_device, gpu->surface, &pm_cnt, 0);
	pms = ArenaPushArray(temp.arena, VkPresentModeKHR, pm_cnt);
	vkGetPhysicalDeviceSurfacePresentModesKHR(gpu->physical_device, gpu->surface, &pm_cnt, pms);

	VkPresentModeKHR chosen_pm = VK_PRESENT_MODE_FIFO_KHR;
	for (U64 i = 0; i < pm_cnt; ++i)
	{
		if (pms[i] == VK_PRESENT_MODE_MAILBOX_KHR)
		{
			chosen_pm = VK_PRESENT_MODE_MAILBOX_KHR;
			break;
		}
	}

	VkExtent2D extnt = {0};
	if (caps.currentExtent.width != max_U32)
	{
		extnt = caps.currentExtent;
	}
	else
	{
		S32 w = 0;
		S32 h = 0;

		glfwGetFramebufferSize(gpu->window, &w, &h);
		extnt.width	 = Clamp(caps.minImageExtent.width, (U32)w, caps.maxImageExtent.width);
		extnt.height = Clamp(caps.minImageExtent.height, (U32)h, caps.maxImageExtent.height);
	}

	U32 image_count = caps.minImageCount + 1;
	if (caps.maxImageCount > 0 && image_count > caps.maxImageCount)
	{
		image_count = caps.maxImageCount;
	}
	if (image_count > GPU_MAX_SWAP_CHAIN_IMAGES)
	{
		image_count = GPU_MAX_SWAP_CHAIN_IMAGES;
	}

	VkSwapchainCreateInfoKHR sc_i = {0};
	sc_i.sType					  = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
	sc_i.surface				  = gpu->surface;
	sc_i.minImageCount			  = image_count;
	sc_i.imageFormat			  = chosen_fmt.format;
	sc_i.imageColorSpace		  = chosen_fmt.colorSpace;
	sc_i.imageExtent			  = extnt;
	sc_i.imageArrayLayers		  = 1;
	sc_i.imageUsage				  = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	sc_i.preTransform			  = caps.currentTransform;
	sc_i.compositeAlpha			  = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	sc_i.presentMode			  = chosen_pm;
	sc_i.clipped				  = VK_TRUE;
	sc_i.oldSwapchain			  = VK_NULL_HANDLE;

	// handle concurrent access if graphics and present are different families
	U32 q_fams[2] = {
		[0] = gpu->graphics_q.family,
		[1] = gpu->present_q.family,
	};

	if (gpu->graphics_q.family == gpu->present_q.family)
	{
		sc_i.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	}
	else
	{
		sc_i.imageSharingMode	   = VK_SHARING_MODE_CONCURRENT;
		sc_i.queueFamilyIndexCount = ArrayCount(q_fams);
		sc_i.pQueueFamilyIndices   = q_fams;
	}

	VkResult res = vkCreateSwapchainKHR(gpu->device, &sc_i, 0, &gpu->frame.swap_chain);
	if (res != VK_SUCCESS)
	{
		YALOG_FATAL_F("vkCreateSwapchainKHR -> %s", string_VkResult(res));
		abort();
	}

	// retrieve images
	vkGetSwapchainImagesKHR(gpu->device, gpu->frame.swap_chain, &gpu->frame.image_count, 0);
	vkGetSwapchainImagesKHR(gpu->device, gpu->frame.swap_chain, &gpu->frame.image_count, gpu->frame.images);

	gpu->frame.format = chosen_fmt.format;
	gpu->frame.extent = extnt;

	// create image views
	for (U32 i = 0; i < gpu->frame.image_count; i++)
	{
		VkImageViewCreateInfo view_info			  = {0};
		view_info.sType							  = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
		view_info.image							  = gpu->frame.images[i];
		view_info.viewType						  = VK_IMAGE_VIEW_TYPE_2D;
		view_info.format						  = gpu->frame.format;
		view_info.components.r					  = VK_COMPONENT_SWIZZLE_IDENTITY; // maps to itself
		view_info.components.g					  = VK_COMPONENT_SWIZZLE_IDENTITY; // maps to itself
		view_info.components.b					  = VK_COMPONENT_SWIZZLE_IDENTITY; // maps to itself
		view_info.components.a					  = VK_COMPONENT_SWIZZLE_IDENTITY; // maps to itself
		view_info.subresourceRange.aspectMask	  = VK_IMAGE_ASPECT_COLOR_BIT;
		view_info.subresourceRange.baseMipLevel	  = 0;
		view_info.subresourceRange.levelCount	  = 1;
		view_info.subresourceRange.baseArrayLayer = 0;
		view_info.subresourceRange.layerCount	  = 1;

		res = vkCreateImageView(gpu->device, &view_info, 0, &gpu->frame.views[i]);
		if (res != VK_SUCCESS)
		{
			YALOG_FATAL_F("vkCreateImageView[%u] -> %s", i, string_VkResult(res));
			abort();
		}

		VkSemaphoreCreateInfo ia_sem_i = {0};
		ia_sem_i.sType				   = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

		res = vkCreateSemaphore(gpu->device, &ia_sem_i, 0, &gpu->frame.image_available_sems[i]);
		if (res != VK_SUCCESS)
		{
			YALOG_FATAL_F("vkCreateSemaphore[%u] -> %s", i, string_VkResult(res));
			abort();
		}

		VkSemaphoreCreateInfo rf_sem_i = {0};
		rf_sem_i.sType				   = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

		res = vkCreateSemaphore(gpu->device, &rf_sem_i, 0, &gpu->frame.render_finished_sems[i]);
		if (res != VK_SUCCESS)
		{
			YALOG_FATAL_F("vkCreateSemaphore[%u] -> %s", i, string_VkResult(res));
			abort();
		}
	}

	YALOG_INFO_F("swapchain created: %ux%u, %u images, format %s",
				 extnt.width,
				 extnt.height,
				 gpu->frame.image_count,
				 string_VkFormat(gpu->frame.format));

	ArenaTempEnd(temp);
}

internal void GPU_FrameShutdown(GPU_Context* gpu)
{
	for (U32 i = 0; i < gpu->frame.image_count; i++)
	{
		vkDestroySemaphore(gpu->device, gpu->frame.image_available_sems[i], 0);
		vkDestroySemaphore(gpu->device, gpu->frame.render_finished_sems[i], 0);
		vkDestroyImageView(gpu->device, gpu->frame.views[i], 0);
	}
	vkDestroySwapchainKHR(gpu->device, gpu->frame.swap_chain, 0);
}

internal void GPU_FrameRebuild(GPU_Context* gpu)
{
	vkDeviceWaitIdle(gpu->device);
	GPU_FrameShutdown(gpu);
	GPU_FrameInit(gpu);
}

internal void GPU_CommandsInit(GPU_Context* gpu)
{
	VkCommandPoolCreateInfo cp_i = {0};
	cp_i.sType					 = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
	cp_i.queueFamilyIndex		 = gpu->graphics_q.family;
	cp_i.flags					 = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

	VkResult res = vkCreateCommandPool(gpu->device, &cp_i, 0, &gpu->commands.cmd_pool);
	if (res != VK_SUCCESS)
	{
		YALOG_FATAL_F("vkCreateCommandPool -> %s", string_VkResult(res));
		abort();
	}

	for (U64 i = 0; i < GPU_FRAMES_IN_FLIGHT; ++i)
	{
		VkCommandBufferAllocateInfo ca_i = {0};
		ca_i.sType						 = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
		ca_i.commandPool				 = gpu->commands.cmd_pool;
		ca_i.level						 = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
		ca_i.commandBufferCount			 = 1;
		VkResult res					 = vkAllocateCommandBuffers(gpu->device, &ca_i, &gpu->commands.frames[i].cmd);
		if (res != VK_SUCCESS)
		{
			YALOG_FATAL_F("vkAllocateCommandBuffers -> %s", string_VkResult(res));
			abort();
		}

		// in flight fence
		VkFenceCreateInfo if_f_i = {0};
		if_f_i.sType			 = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
		if_f_i.flags			 = VK_FENCE_CREATE_SIGNALED_BIT;
		res						 = vkCreateFence(gpu->device, &if_f_i, 0, &gpu->commands.frames[i].in_flight);
		if (res != VK_SUCCESS)
		{
			YALOG_FATAL_F("vkCreateFence -> %s", string_VkResult(res));
			abort();
		}
	}
}

internal void GPU_CommandsShutdown(GPU_Context* gpu)
{
	for (U64 i = 0; i < GPU_FRAMES_IN_FLIGHT; i++)
	{
		vkDestroyFence(gpu->device, gpu->commands.frames[i].in_flight, 0);
	}
	vkDestroyCommandPool(gpu->device, gpu->commands.cmd_pool, 0);
	// command buffers freed automatically with pool
}

internal void GPU_DrawFrame(GPU_Context* gpu)
{
	// find out about current frame_idx
	// get the frame's semaphore
	// wait for fences
	// acquire next image in swap chain
	// check frame is healthy, if not rebuild
	// record command buffer
	// submit command buffer to queue
	U32			   curr_f_i = gpu->commands.current_frame;
	GPU_FrameSync* curr_f_s = &gpu->commands.frames[curr_f_i];

	VkResult wait_res = vkWaitForFences(gpu->device, 1, &curr_f_s->in_flight, VK_TRUE, max_U64);
	if (wait_res != VK_SUCCESS)
	{
		YALOG_FATAL_F("vkWaitForFences -> %s", string_VkResult(wait_res));
		abort();
	}
	vkResetFences(gpu->device, 1, &curr_f_s->in_flight);

	U32		 sc_im_i = 0;
	VkResult res	 = vkAcquireNextImageKHR(gpu->device,
											 gpu->frame.swap_chain,
											 max_U64,
											 gpu->frame.image_available_sems[curr_f_i],
											 VK_NULL_HANDLE,
											 &sc_im_i);

	if (res != VK_SUCCESS)
	{
		if (res == VK_ERROR_OUT_OF_DATE_KHR || res == VK_SUBOPTIMAL_KHR)
		{
			GPU_FrameRebuild(gpu);
			return;
		}
		else
		{
			YALOG_FATAL_F("vkAcquireNextImageKHR[%u] -> %s", curr_f_i, string_VkResult(res));
			abort();
		}
	}

	vkResetCommandBuffer(curr_f_s->cmd, 0);

	VkCommandBufferBeginInfo cm_b_i = {0};
	cm_b_i.sType					= VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	vkBeginCommandBuffer(curr_f_s->cmd, &cm_b_i);
	{
		VkImageMemoryBarrier2 barrier = {0};
		barrier.sType				  = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
		barrier.srcStageMask		  = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
		barrier.srcAccessMask		  = 0;
		barrier.dstStageMask		  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
		barrier.dstAccessMask		  = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
		barrier.oldLayout			  = VK_IMAGE_LAYOUT_UNDEFINED;
		barrier.newLayout			  = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		barrier.image				  = gpu->frame.images[sc_im_i];
		barrier.subresourceRange	  = (VkImageSubresourceRange){
			.aspectMask		= VK_IMAGE_ASPECT_COLOR_BIT,
			.baseMipLevel	= 0,
			.levelCount		= 1,
			.baseArrayLayer = 0,
			.layerCount		= 1,
		};

		VkDependencyInfo dep_info		 = {0};
		dep_info.sType					 = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
		dep_info.imageMemoryBarrierCount = 1;
		dep_info.pImageMemoryBarriers	 = &barrier;
		vkCmdPipelineBarrier2(curr_f_s->cmd, &dep_info);

		{
			VkRenderingAttachmentInfo color_attachment = {0};
			color_attachment.sType					   = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
			color_attachment.imageView				   = gpu->frame.views[sc_im_i];
			color_attachment.imageLayout			   = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
			color_attachment.loadOp					   = VK_ATTACHMENT_LOAD_OP_CLEAR;
			color_attachment.storeOp				   = VK_ATTACHMENT_STORE_OP_STORE;
			color_attachment.clearValue				   = (VkClearValue){.color = {.float32 = {0.1f, 0.1f, 0.2f, 1.0f}}};

			VkRenderingInfo rendering_info		= {0};
			rendering_info.sType				= VK_STRUCTURE_TYPE_RENDERING_INFO;
			rendering_info.renderArea.offset	= (VkOffset2D){0, 0};
			rendering_info.renderArea.extent	= gpu->frame.extent;
			rendering_info.layerCount			= 1;
			rendering_info.colorAttachmentCount = 1;
			rendering_info.pColorAttachments	= &color_attachment;

			vkCmdBeginRendering(curr_f_s->cmd, &rendering_info);
			vkCmdEndRendering(curr_f_s->cmd);
		}

		barrier.srcStageMask  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
		barrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
		barrier.dstStageMask  = VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT;
		barrier.dstAccessMask = 0;
		barrier.oldLayout	  = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		barrier.newLayout	  = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
		vkCmdPipelineBarrier2(curr_f_s->cmd, &dep_info);
	}
	vkEndCommandBuffer(curr_f_s->cmd);

	// 1. What should I wait on before starting?
	// 2. What work should I actually do?
	// 3. What stage of my pipeline needs to wait?
	// 4. What should I signal when I'm done?
	VkPipelineStageFlags wait_stages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};

	VkSubmitInfo q_submit_i			= {0};
	q_submit_i.sType				= VK_STRUCTURE_TYPE_SUBMIT_INFO;
	q_submit_i.waitSemaphoreCount	= 1;
	q_submit_i.pWaitSemaphores		= &gpu->frame.image_available_sems[curr_f_i];
	q_submit_i.pWaitDstStageMask	= wait_stages;
	q_submit_i.commandBufferCount	= 1;
	q_submit_i.pCommandBuffers		= &curr_f_s->cmd;
	q_submit_i.signalSemaphoreCount = 1;
	q_submit_i.pSignalSemaphores	= &gpu->frame.render_finished_sems[sc_im_i];

	vkQueueSubmit(gpu->graphics_q.queue, 1, &q_submit_i, curr_f_s->in_flight);

	VkPresentInfoKHR pr_i	= {0};
	pr_i.sType				= VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
	pr_i.waitSemaphoreCount = 1;
	pr_i.pWaitSemaphores	= &gpu->frame.render_finished_sems[sc_im_i];
	pr_i.swapchainCount		= 1;
	pr_i.pSwapchains		= &gpu->frame.swap_chain;
	pr_i.pImageIndices		= &sc_im_i;

	res = vkQueuePresentKHR(gpu->present_q.queue, &pr_i);
	if (res != VK_SUCCESS)
	{
		if (res == VK_ERROR_OUT_OF_DATE_KHR || res == VK_SUBOPTIMAL_KHR)
		{
			GPU_FrameRebuild(gpu);
			return;
		}
		else
		{
			YALOG_FATAL_F("vkQueuePresentKHR[%u] -> %s", sc_im_i, string_VkResult(res));
			abort();
		}
	}

	gpu->commands.current_frame = (curr_f_i + 1) % GPU_FRAMES_IN_FLIGHT;
}
