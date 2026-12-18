#include"Diagnostics.hpp"

namespace lapis {
        DiagnosticCallback& diagnosticCallback()
        {
            static DiagnosticCallback callback =
                [](DiagnosticLevel level, std::string_view message) {
                std::osyncstream(std::cerr)
                    << "lapisalgos "
                    << (level == DiagnosticLevel::Error
                        ? "error: " : "warning: ")
                    << message << '\n';
                };

            return callback;
        }
        void setLapisAlgosDiagnosticCallback(DiagnosticCallback callback)
        {
            diagnosticCallback() = std::move(callback);
        }
        void emitLapisAlgosDiagnostic(DiagnosticLevel level, std::string_view message)
        {
            if (!diagnosticCallback()) return;
            diagnosticCallback()(level, message);
        }
}
