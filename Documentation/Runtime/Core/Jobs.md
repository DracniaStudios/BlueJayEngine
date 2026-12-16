# Jobs

functions in `BlueJay::Jobs` / Implemented in: [`Core/Jobs/Jobs.h`](../../../Source/Runtime/Core/Jobs/Jobs.h)

## Description

Splits a loop into chunks that may run on worker threads.

[ParallelFor](#parallelfor) calls a function once per chunk of a range of item indices and returns when every chunk has run. Write the function so that each chunk writes only its own items. Then the result is the same whether the chunks run in order on one thread or at the same time on many.

The current implementation is serial: it runs the chunks in order on the calling thread, and [WorkerCount](#workercount) returns 1. Callers are written against this API now, so a threaded scheduler (enkiTS, per the Roadmap) can be plugged in later without changing them.

```cpp
#include <Core/Jobs/Jobs.h>

std::vector<float> depths(draws.size());
BlueJay::Jobs::ParallelFor(uint32_t(draws.size()), 64,
    [&](uint32_t begin, uint32_t end) {
        for (uint32_t i = begin; i < end; ++i) {
            depths[i] = ViewDepth(draws[i]);   // writes only item i
        }
    });
```

Additional resources: [FramePipeline](../Rendering/FramePipeline.md).

## Functions

| Function | Description |
| --- | --- |
| [ParallelFor](#parallelfor) | Runs a function once per chunk of `[0, count)`. |
| [WorkerCount](#workercount) | Threads that ParallelFor can use. |

## Related Types

| Type | Description |
| --- | --- |
| [RangeFunction](#rangefunction) | Function pointer called for each chunk. |

---

## RangeFunction

### Declaration

```cpp
using RangeFunction = void (*)(void* context, uint32_t begin, uint32_t end);
```

### Description

Function pointer called for each chunk, with the half-open range `[begin, end)` of item indices and the `context` pointer given to `ParallelFor`.

A plain function pointer plus a context pointer allocates no memory, unlike `std::function`.

---

## ParallelFor

### Declaration

```cpp
void ParallelFor(uint32_t count, uint32_t grain, RangeFunction function, void* context);

template <class Function>
void ParallelFor(uint32_t count, uint32_t grain, Function&& function);
```

### Parameters

| Parameter | Description |
| --- | --- |
| `count` | Number of items. The range is `[0, count)`. |
| `grain` | Most items in one chunk. 0 is treated as 1. |
| `function` | Called once per chunk. The first form takes a [RangeFunction](#rangefunction); the second takes any callable with the signature `void(uint32_t begin, uint32_t end)`, such as a lambda. |
| `context` | Passed unchanged to `function`. First form only. |

### Description

Runs a function once per chunk of `[0, count)` and returns after every chunk has run.

Chunks may run on any thread and in any order. The function must write only to its own items and must not depend on the order chunks run in. With `count` equal to 0 the function is not called.

The lambda form wraps the lambda in a `RangeFunction` and passes the lambda's address as the context. The lambda only has to live until `ParallelFor` returns, so capturing by reference is safe.

---

## WorkerCount

### Declaration

```cpp
uint32_t WorkerCount();
```

### Returns

**uint32_t** Threads that [ParallelFor](#parallelfor) can use. Returns 1 until a threaded scheduler is plugged in.

### Description

Use it to size per-thread scratch data, so that code written today still works when the count grows.
