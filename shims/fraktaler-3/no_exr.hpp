/*
  param.cc can read parameters from an OpenEXR file, and there isn't an option to
  disable this. We never call it, so these types let it compile without the
  library. They describe a file with no parts.
*/
#pragma once
#include <string>

struct Attribute {
  virtual ~Attribute() = default;
};

struct StringAttribute : Attribute {
  std::string value() const { return {}; }
};

struct Header {
  struct ConstIterator {
    const char *name() const { return ""; }
    const Attribute &attribute() const { return a; }
    ConstIterator &operator++() { return *this; }
    bool operator!=(const ConstIterator &) const { return false; }
    Attribute a;
  };
  ConstIterator begin() const { return {}; }
  ConstIterator end() const { return {}; }
};

struct MultiPartInputFile {
  explicit MultiPartInputFile(const char *) {}
  int parts() const { return 0; }
  const Header &header(int) const { return h; }
  Header h;
};
