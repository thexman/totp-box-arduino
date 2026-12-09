#pragma once

// Shared lifecycle: begin() prepares the module; update() advances it and is
// safe to call every loop pass. Modules with nothing to do each loop still
// implement an empty update().
class Module {
 public:
  // Returns false when the module is missing or failed to start.
  virtual bool begin() = 0;
  virtual void update() = 0;
};
