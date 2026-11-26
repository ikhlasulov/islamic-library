#include "Core.h"

Core::Core() : m_handle(library_core_new()) {}

Core::~Core() {
    if (m_handle) {
        library_core_free(m_handle);
    }
}

QString takeCoreString(char *value) {
    if (!value) {
        return {};
    }
    const QString result = QString::fromUtf8(value);
    library_core_free_string(value);
    return result;
}
