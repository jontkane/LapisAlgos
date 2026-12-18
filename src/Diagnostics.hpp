#pragma once
#ifndef DIAGNOSTICS_HPP
#define DIAGNOSTICS_HPP

#include"algos_pch.hpp"

namespace lapis {

    enum class DiagnosticLevel {
        Warning,
        Error
    };

    using DiagnosticCallback = std::function<void(DiagnosticLevel level, std::string_view message)>;

    //setting the callback to nullptr will disable diagnostics
    void setLapisAlgosDiagnosticCallback(DiagnosticCallback callback);

    void emitLapisAlgosDiagnostic(DiagnosticLevel level, std::string_view message);
}

#endif

