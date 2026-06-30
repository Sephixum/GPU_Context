#include "base/base_include.h"
#include "vendor.h"
#include "app/app.h"
#include "gpu/gpu_context.h"

int main(void)
{
	App_Context ctx = {0};
	App_ContextInit(&ctx);
	App_ContextRun(&ctx);
	App_ContextShutdown(&ctx);
}

#include "base/base_include.c"
#include "vendor.c"
#include "app/app.c"
#include "gpu/gpu_context.c"
