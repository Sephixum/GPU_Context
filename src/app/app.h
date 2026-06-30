#ifndef APP_H
#define APP_H

#include "../gpu/gpu_context.h"

typedef struct App_Context App_Context;
struct App_Context
{
	GPU_Context gpu;
};

internal void App_ContextInit(App_Context* app);
internal void App_ContextShutdown(App_Context* app);
internal void App_ContextRun(App_Context* ctx);

#endif // APP_H
