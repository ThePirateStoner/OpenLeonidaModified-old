#pragma once

#include "ol/offsets.hpp"

/*
 * Some game functions belong to a running script and crash when none is active.
 * Use ScriptScope to borrow the game's main script briefly while calling natives.
 */

namespace ol {

class ScriptScope {
  public:
    ScriptScope();
    ~ScriptScope();

    ScriptScope(const ScriptScope &) = delete;
    ScriptScope &operator=(const ScriptScope &) = delete;

    explicit operator bool() const { return isOn_; }

  private:
    uintptr_t slot_ = 0;
    bool isOn_ = false;
};

/* The number of the script that is running, or 0. */
uint32_t runningScript();

/* Reset cached TLS slot offset (used by tests). */
void resetScriptSlot();

extern uintptr_t (*threadEnd)();

} // namespace ol
