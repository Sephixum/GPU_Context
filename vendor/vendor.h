#pragma once

// volk must come before vulkan
#include "volk.h"

// vma after volk so it picks up volk's function pointers
#define VMA_STATIC_VULKAN_FUNCTIONS 0
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 0
#include "vk_mem_alloc.h"

// glfw after vulkan
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

// yalog or whatever else
#include "yalog.h"
