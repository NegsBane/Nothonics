#pragma once

// Nothonics rendering hardware interface.
//
// The API is shaped around the engine, not around a GPU API. One backend is compiled per target
// (Vulkan on Windows; WebGPU on the Web), so calls are direct function calls
// with no virtual dispatch. Objects are opaque pointers owned by the Device.
//
//   Device.h      devices, capability tiers, frames, queues, submission, uploads, device loss
//   Resources.h   buffers, textures, views, samplers, bind groups, bindless heap
//   Pipeline.h    shader modules, pipeline layouts, graphics / mesh / compute pipelines
//   Commands.h    barriers, rendering, draws, dispatches, copies, queries, markers
//   RayTracing.h  acceleration structures, ray tracing pipelines
//   Reflection.h  SPIR-V reflection
//   ShaderReload.h  shaders that change while the program runs
//   Format.h      formats

#include <Nothonics/RHI/Commands.h>
#include <Nothonics/RHI/Device.h>
#include <Nothonics/RHI/Format.h>
#include <Nothonics/RHI/Pipeline.h>
#include <Nothonics/RHI/RayTracing.h>
#include <Nothonics/RHI/Reflection.h>
#include <Nothonics/RHI/Resources.h>
#include <Nothonics/RHI/ShaderReload.h>
#include <Nothonics/RHI/Types.h>
