#pragma once

#include <nanobind/nanobind.h>

// Declaración con NB_EXPORT para coincidir con la definición de NB_MODULE
extern "C" NB_EXPORT PyObject* PyInit_visemu();
