#ifndef GPU_CONTEXT_H
#define GPU_CONTEXT_H

#include "base/base_arena.h"
#include "vendor.h"
#include <vulkan/vulkan_core.h>

#define GPU_MAX_SWAP_CHAIN_IMAGES (U32)8
#define GPU_FRAMES_IN_FLIGHT (U32)2

typedef struct GPU_Queue GPU_Queue;
struct GPU_Queue
{
	VkQueue queue;
	U32		family;
};

typedef struct GPU_Frame GPU_Frame;
struct GPU_Frame
{
	VkSwapchainKHR swap_chain;
	VkFormat	   format;
	VkExtent2D	   extent;
	VkImage		   images[GPU_MAX_SWAP_CHAIN_IMAGES];
	VkImageView	   views[GPU_MAX_SWAP_CHAIN_IMAGES];
	VkSemaphore	   image_available_sems[GPU_MAX_SWAP_CHAIN_IMAGES];
	VkSemaphore	   render_finished_sems[GPU_MAX_SWAP_CHAIN_IMAGES];
	U32			   image_count;
};

typedef struct GPU_FrameSync GPU_FrameSync;
struct GPU_FrameSync
{
	VkCommandBuffer cmd;
	VkFence			in_flight;
};

typedef struct GPU_Commands GPU_Commands;
struct GPU_Commands
{
	VkCommandPool cmd_pool;
	GPU_FrameSync frames[GPU_FRAMES_IN_FLIGHT];
	U32			  current_frame;
};

typedef struct GPU_Context GPU_Context;
struct GPU_Context
{
	Arena*		 arena;
	VmaAllocator vma_allocator;

	GLFWwindow* window;
	B32			frame_buffer_resized;

	VkInstance				 instance;
	VkSurfaceKHR			 surface;
	VkDebugUtilsMessengerEXT debug_messenger;
	VkPhysicalDevice		 physical_device;
	VkDevice				 device;

	GPU_Queue graphics_q;
	GPU_Queue present_q;
	GPU_Queue transfer_q;

	GPU_Frame	 frame;
	GPU_Commands commands;
};

////////////////////////////////
// Context realted public funcs
internal void GPU_ContextInit(GPU_Context* gpu, GLFWwindow* window, Arena* arena);
internal void GPU_ContextShutdown(GPU_Context* gpu);

////////////////////////////////
// Frame realted public funcs
internal void GPU_FrameInit(GPU_Context* gpu);
internal void GPU_FrameShutdown(GPU_Context* gpu);
internal void GPU_FrameRebuild(GPU_Context* gpu);

////////////////////////////////
// Command realted public funcs
internal void GPU_CommandsInit(GPU_Context* gpu);
internal void GPU_CommandsShutdown(GPU_Context* gpu);

////////////////////////////////
// Draw frame
internal void GPU_DrawFrame(GPU_Context* gpu);

#endif // GPU_CONTEXT_H
