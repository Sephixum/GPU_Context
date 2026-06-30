#include "app.h"
#include "gpu/gpu_context.h"
#include "yalog.h"
#include <GLFW/glfw3.h>
#include <stdlib.h>

internal void App_ContextInit(App_Context* app)
{
	if (glfwInit() != GLFW_TRUE)
	{
		YALOG_FATAL("glfwInit() failed");
		abort();
	}

	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

	Arena*		arena  = ArenaAlloc();
	GLFWwindow* window = glfwCreateWindow(800, 600, "GLINT", 0, 0);

	GPU_ContextInit(&app->gpu, window, arena);

	glfwSetWindowUserPointer(window, app);
}

internal void App_ContextShutdown(App_Context* app)
{
	GPU_ContextShutdown(&app->gpu);
}

internal void App_ContextRun(App_Context* ctx)
{
	while (!glfwWindowShouldClose(ctx->gpu.window))
	{
		glfwPollEvents();
		GPU_DrawFrame(&ctx->gpu);
	}
	vkDeviceWaitIdle(ctx->gpu.device);
}
