#pragma once

#include <Nothonics/Core/Types.h>

// Declares a function implemented by the JavaScript loader (import module "nothonics").
#define NT_WEB_IMPORT(name) __attribute__((import_module("nothonics"), import_name(#name)))
