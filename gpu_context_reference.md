# GPU Context Reference

A map of what was built, why each piece exists, and how the frame loop fits together. Read this before touching `gpu_context.c` again instead of re-deriving it from scratch.

## The struct hierarchy

```
GPU_Context
├── instance, surface, debug_messenger        (one-time, app lifetime)
├── physical_device, device                   (one-time, app lifetime)
├── graphics_q / present_q / transfer_q        (GPU_Queue: VkQueue + family index)
├── vma_allocator                              (app lifetime)
├── frame   → GPU_Frame                        (swapchain, recreated on resize)
└── commands → GPU_Commands                    (command pool, recreated rarely)
```

### GPU_Frame — everything tied to the swapchain

```c
struct GPU_Frame {
    VkSwapchainKHR swap_chain;
    VkFormat       format;
    VkExtent2D     extent;
    VkImage        images[N];
    VkImageView    views[N];
    VkSemaphore    image_available_sems[N];   // one per swapchain image
    VkSemaphore    render_finished_sems[N];   // one per swapchain image
    U32            image_count;
};
```

Everything here gets destroyed and recreated together in `GPU_FrameRebuild` (called on resize or `VK_ERROR_OUT_OF_DATE_KHR`).

**Why semaphores live here, not in commands:** semaphores tied to presenting a *specific image* must be indexed by swapchain image index, not by frame-in-flight index. Frame count (e.g. 2) and image count (e.g. 5) are different numbers — indexing by the wrong one causes semaphore reuse violations (a binary semaphore can't be signaled twice before being waited on).

### GPU_Commands — everything tied to recording and CPU/GPU sync

```c
struct GPU_FrameSync {
    VkCommandBuffer cmd;
    VkFence         in_flight;
};

struct GPU_Commands {
    VkCommandPool cmd_pool;
    GPU_FrameSync frames[GPU_FRAMES_IN_FLIGHT];  // 2, not tied to image count
    U32           current_frame;
};
```

One command buffer and one fence per frame-in-flight. The fence is how the **CPU** knows a command buffer is safe to re-record (GPU is done reading it).

## The two synchronization primitives, and why both exist

```
Semaphores → GPU-to-GPU sync. The GPU itself enforces ordering between
             queue operations (acquire → submit → present). The CPU never
             blocks on these.

Fences     → GPU-to-CPU sync. The CPU calls vkWaitForFences to know when
             it's safe to reuse a resource (here: a command buffer).
```

This is the core insight: two different synchronization problems, two different primitives.

## The frame loop, in order

```
1. vkWaitForFences(in_flight[frame_idx])
   → CPU blocks until GPU is done with this frame's command buffer
   vkResetFences(...)

2. vkAcquireNextImageKHR(..., image_available_sems[frame_idx], ..., &image_idx)
   → returns which swapchain image is ready
   → signals image_available_sems[frame_idx] when the image is actually available
   → NOTE: we don't know image_idx until this call returns, so this is the
     one place we still index by frame_idx out of necessity

3. vkResetCommandBuffer + vkBeginCommandBuffer

4. Record:
   a. barrier: UNDEFINED → COLOR_ATTACHMENT_OPTIMAL
   b. vkCmdBeginRendering / draw calls / vkCmdEndRendering
   c. barrier: COLOR_ATTACHMENT_OPTIMAL → PRESENT_SRC_KHR

5. vkEndCommandBuffer

6. vkQueueSubmit
   waits on   → image_available_sems[frame_idx]   (matches step 2's signal)
   signals    → render_finished_sems[image_idx]    (now we know image_idx)
   signals fence → in_flight[frame_idx]             (for step 1 next time)

7. vkQueuePresentKHR
   waits on   → render_finished_sems[image_idx]    (matches step 6's signal)

8. current_frame = (frame_idx + 1) % GPU_FRAMES_IN_FLIGHT
```

**The rule that matters most:** anything signaled/waited using a specific swapchain image must be indexed by `image_idx`. Anything tied to CPU-side resource reuse (command buffer, fence) is indexed by `frame_idx`. The only exception is the acquire call's wait semaphore, which is indexed by `frame_idx` purely because `image_idx` isn't known yet — everything downstream of acquire switches to `image_idx`.

## Pipeline barriers — why two, and what they mean

A swapchain image's GPU-side memory layout must match what the current operation needs:

```
UNDEFINED              → can't be rendered into or presented
COLOR_ATTACHMENT_OPTIMAL → ready for the GPU to write color into
PRESENT_SRC_KHR         → ready for the presentation engine to display
```

Barrier 1 (`UNDEFINED → COLOR_ATTACHMENT_OPTIMAL`) happens before rendering.
Barrier 2 (`COLOR_ATTACHMENT_OPTIMAL → PRESENT_SRC_KHR`) happens after rendering, before present.

`srcStageMask`/`dstStageMask` on the barrier aren't "wait at the start of pipeline" — they specify *which pipeline stage* the dependency applies to, letting earlier stages (vertex/fragment shading) proceed before the dependency is needed. This is a performance detail, not just correctness.

## Init order (GPU_ContextInit)

```
volkInitialize
GPU_CreateInstance        (+ validation layers, debug extension)
volkLoadInstance
GPU_CreateDebugMessenger
GPU_CreateSurface
GPU_SelectPhysicalDevice  (scores devices, finds queue families)
GPU_CreateLogicalDevice   (dedups queue families, enables 1.2/1.3 features via pNext chain)
GPU_InitVMA
GPU_FrameInit             (swapchain, views, per-image semaphores)
GPU_CommandsInit          (pool, per-frame command buffers, fences)
```

Shutdown is the exact reverse.

## Things that bit us, worth remembering

1. **Queue family dedup**: graphics/present/transfer can share the same family index. Only create one `VkDeviceQueueCreateInfo` per *unique* index, or `vkCreateDevice` fails silently in confusing ways downstream.

2. **`VkPhysicalDeviceFeatures2` + `pNext` chain**: when using `features2`, `VkDeviceCreateInfo.pEnabledFeatures` must be `NULL` — the features live in the chain instead. Mixing both is invalid.

3. **Enumeration pattern**: `vkGet*(..., &count, NULL)` then `vkGet*(..., &count, array)` — always two calls unless you already know a fixed max and accept Vulkan writing back the real count into a pre-sized array.

4. **Semaphore-per-image, not per-frame-in-flight**: the bug that took the longest to find. If frame count ≠ image count, indexing swapchain-related semaphores by frame index will eventually cause a reuse collision. The validation layer's own hint text spells out the fix.

5. **`vkWaitForFences` timeout is in nanoseconds.** `10` is not "wait 10ms", it's 10 nanoseconds — effectively no wait. Use `UINT64_MAX` (`max_U64`) to mean "wait forever."

## What's next

- `gpu_resource.c` — the persistent-mapped mesh arena (vertex/index buffers, free list for runtime load/unload)
- `gpu_pipeline.c` — shader modules, vertex input layout, rasterization state, the actual `VkPipeline`
- First triangle draw call into the existing frame loop — no new sync code needed, it slots into the `vkCmdBeginRendering`/`vkCmdEndRendering` block already built
