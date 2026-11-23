#pragma once
////////////////////////////////////////////////////////////////////////////////
// GeoEffConfig.h -- run configuration for the GeoEff executables from FHiCL.
//
// Every executable accepts
//     --fcl <file.fcl>   run configuration (optional)
// plus its usual positional arguments. Without --fcl every value falls back to
// the built-in default, which is the value that used to be hard-coded, so
// running without a configuration reproduces the previous behaviour exactly.
// Every value that is read is printed as a "[GeoEff cfg]" line, so job logs
// record the effective configuration.
//
// Works with both FHiCL implementations used by CAFAna:
//   * UPS fhiclcpp (shared libraries, cetlib file lookup)
//   * fhiclcpp-simple (header-only; used for the standalone/grid builds)
//
// #include lookup order (both implementations):
//   directory of the top-level fcl, $FHICL_FILE_PATH,
//   <exe dir>/../fcl (standalone build tree, grid bundles),
//   <exe dir>/../fcl/PRISM/GeoEff (CAFAna install)
// The search path is also exported as FHICL_FILE_PATH for this process,
// because fhiclcpp-simple only looks there.
////////////////////////////////////////////////////////////////////////////////

#include "fhiclcpp/ParameterSet.h"

#if __has_include("fhiclcpp/types/ParameterSet.hxx")
#define GEOEFF_FHICLCPP_SIMPLE 1
#else
#include "cetlib/filepath_maker.h"
#endif

#include <climits>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <unistd.h>

namespace geoeff {

namespace detail {

inline std::string DirName(std::string const &path) {
  std::size_t pos = path.find_last_of('/');
  if (pos == std::string::npos) return ".";
  if (pos == 0) return "/";
  return path.substr(0, pos);
}

inline std::string ExeDir() {
  char buf[PATH_MAX];
  ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
  if (n <= 0) return "";
  buf[n] = '\0';
  return DirName(buf);
}

template <typename T> std::string ToString(T const &v) {
  std::ostringstream ss;
  ss << std::boolalpha << v;
  return ss.str();
}
inline std::string ToString(std::string const &v) { return "\"" + v + "\""; }
template <typename T> std::string ToString(std::vector<T> const &v) {
  std::string s = "[";
  for (std::size_t i = 0; i < v.size(); ++i) {
    if (i) s += ", ";
    s += ToString(v[i]);
  }
  return s + "]";
}

} // namespace detail

class Config {
public:
  bool Loaded() const { return loaded_; }
  std::string const &File() const { return file_; }
  fhicl::ParameterSet const &PSet() const { return ps_; }

  void Load(std::string const &fcl) {
    std::string path = detail::DirName(fcl);
    if (char const *env = std::getenv("FHICL_FILE_PATH")) {
      if (*env) path += std::string(":") + env;
    }
    std::string const exe = detail::ExeDir();
    if (!exe.empty()) {
      path += ":" + exe + "/../fcl:" + exe + "/../fcl/PRISM/GeoEff";
    }
    setenv("FHICL_FILE_PATH", path.c_str(), 1);

#ifdef GEOEFF_FHICLCPP_SIMPLE
    // fhiclcpp-simple opens names containing a '/' directly and looks up bare
    // names in FHICL_FILE_PATH (which starts with the fcl's own directory).
    ps_ = fhicl::make_ParameterSet(fcl);
#else
    cet::filepath_first_absolute_or_lookup_with_dot maker(path);
    ps_ = fhicl::ParameterSet::make(fcl, maker);
#endif
    loaded_ = true;
    file_ = fcl;
    std::cout << "[GeoEff cfg] loaded " << fcl << std::endl;
  }

  /// True if the (possibly dotted, e.g. "osc.dmsq32") key is set in the fcl.
  bool Has(std::string const &key) const {
    fhicl::ParameterSet const *ps = nullptr;
    std::string leaf;
    return Resolve(key, ps, leaf);
  }

  /// Value of key, or def if there is no fcl or the key is not set.
  template <typename T> T Get(std::string const &key, T const &def) const {
    fhicl::ParameterSet const *ps = nullptr;
    std::string leaf;
    bool const set = Resolve(key, ps, leaf);
    T value = set ? ps->get<T>(leaf) : def;
    std::cout << "[GeoEff cfg] " << key << " = " << detail::ToString(value)
              << (set ? "" : "  (default)") << std::endl;
    return value;
  }

  /// Sub-table (empty if not set). Not logged; log its values via Get.
  fhicl::ParameterSet GetPSet(std::string const &key) const {
    fhicl::ParameterSet const *ps = nullptr;
    std::string leaf;
    if (!Resolve(key, ps, leaf)) return fhicl::ParameterSet();
    return ps->get<fhicl::ParameterSet>(leaf);
  }

private:
  // Walk dotted keys table by table, so that both FHiCL implementations
  // behave the same.
  bool Resolve(std::string const &key, fhicl::ParameterSet const *&ps,
               std::string &leaf) const {
    if (!loaded_) return false;
    holder_.clear();
    ps = &ps_;
    std::string rest = key;
    std::size_t dot;
    while ((dot = rest.find('.')) != std::string::npos) {
      std::string const table = rest.substr(0, dot);
      if (!ps->has_key(table)) return false;
      holder_.push_back(ps->get<fhicl::ParameterSet>(table));
      ps = &holder_.back();
      rest = rest.substr(dot + 1);
    }
    leaf = rest;
    return ps->has_key(leaf);
  }

  fhicl::ParameterSet ps_;
  bool loaded_ = false;
  std::string file_;
  // Sub-tables visited by Resolve; a deque keeps pointers to its elements valid.
  mutable std::deque<fhicl::ParameterSet> holder_;
};

/// Command-line options common to all GeoEff executables. The recognised
/// options are removed; everything else is returned as positional arguments
/// in their original order.
struct Args {
  std::vector<std::string> positional;
  std::string fcl;  // --fcl
  std::string out;  // --out (output file, overrides the fcl)
  bool has_seed = false;
  long seed = 0;    // --seed
};

inline Args ParseArgs(int argc, char const *const *argv, Config &cfg,
                      std::string const &usage) {
  Args args;
  for (int i = 1; i < argc; ++i) {
    std::string const a = argv[i];
    auto value = [&](char const *opt) -> std::string {
      if (i + 1 >= argc) {
        std::cerr << "[ERROR] " << opt << " needs a value.\n" << usage << std::endl;
        std::exit(1);
      }
      return argv[++i];
    };
    if (a == "-h" || a == "--help") {
      std::cout << usage << std::endl;
      std::exit(0);
    } else if (a == "--fcl") {
      args.fcl = value("--fcl");
    } else if (a == "--out") {
      args.out = value("--out");
    } else if (a == "--seed") {
      args.seed = std::stol(value("--seed"));
      args.has_seed = true;
    } else {
      args.positional.push_back(a);
    }
  }
  if (!args.fcl.empty()) {
    try {
      cfg.Load(args.fcl);
    } catch (std::exception const &e) {
      std::cerr << "[ERROR] Failed to read fcl " << args.fcl << ":\n"
                << e.what() << std::endl;
      std::exit(1);
    }
  } else {
    std::cout << "[GeoEff cfg] no --fcl given, using built-in defaults"
              << std::endl;
  }
  return args;
}

} // namespace geoeff
