/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/

#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include <pybind11/pybind11.h>
#include <pybind11/stl_bind.h>
#include <pybind11/numpy.h>

#include "engine/PulseEngineThunk.h"
#include "engine/PulseEnginePool.h"

namespace py = pybind11;

void PulseEngineBind(py::module &m)
{
  py::class_<PulseEngineThunk>(m, "Engine", py::buffer_protocol())
    .def(py::init<eModelType,const std::string&>())
    .def("clear", &PulseEngineThunk::Clear)
    .def("is_valid_patient", &PulseEngineThunk::IsValidPatient)
    .def("serialize_from_file", &PulseEngineThunk::SerializeFromFile)
    .def("serialize_to_file", &PulseEngineThunk::SerializeToFile)
    .def("serialize_from_string", &PulseEngineThunk::SerializeFromString)
    .def("serialize_to_string", &PulseEngineThunk::SerializeToString)
    .def("initialize_engine", &PulseEngineThunk::InitializeEngine)
    .def("set_configuration_override", &PulseEngineThunk::SetConfigurationOverride)
    .def("get_initial_patient", &PulseEngineThunk::GetInitialPatient)
    .def("log_to_console", &PulseEngineThunk::LogToConsole)
    .def("keep_log_messages", &PulseEngineThunk::KeepLogMessages)
    .def("set_log_filename", &PulseEngineThunk::SetLogFilename)
    .def("pull_log_messages", &PulseEngineThunk::PullLogMessages)
    .def("pull_event_changes", &PulseEngineThunk::PullEventChanges)
    .def("pull_active_events", &PulseEngineThunk::PullActiveEvents)
    .def("process_actions", &PulseEngineThunk::ProcessActions)
    .def("advance_timestep", &PulseEngineThunk::AdvanceTimeStep)
    .def("get_timestep", &PulseEngineThunk::GetTimeStep)
    .def("pull_data", [](PulseEngineThunk& t) -> py::array {
      // This is a copy, but it's pretty small
      // If we need to, we can not copy, and send a buffer info description
      double* r = t.PullDataPtr();
      return py::array(t.DataLength(), r);
      })
    ;
}

void PulseEnginePoolBind(py::module& m)
{
  py::class_<PulseEnginePool>(m, "EnginePool", py::buffer_protocol())
    .def(py::init<size_t, const std::string&>())
    .def("initialize_engines", &PulseEnginePool::InitializeEngines, py::call_guard<py::gil_scoped_acquire>())
    .def("remove_engine", &PulseEnginePool::RemoveEngine, py::call_guard<py::gil_scoped_acquire>())
    .def("process_actions", &PulseEnginePool::ProcessActions, py::call_guard<py::gil_scoped_acquire>())
    .def("pull_data_requested", &PulseEnginePool::PullDataRequested, py::call_guard<py::gil_scoped_acquire>())
    ;
}

