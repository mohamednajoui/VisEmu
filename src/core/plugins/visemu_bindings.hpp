#pragma once

#include <nanobind/nanobind.h>

// amb NB_EXPORT coincideix amb NB_MODULE
extern "C" NB_EXPORT PyObject* PyInit_visemu();
