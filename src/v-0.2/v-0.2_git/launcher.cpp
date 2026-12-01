#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace fs = std::filesystem;

static void print_banner() {
  std::cout <<
    "\033[1;36m"
    " ██╗    ██╗███████╗ ██████╗████████╗██╗     \n"
    " ██║    ██║██╔════╝██╔════╝╚══██╔══╝██║     \n"
    " ██║ █╗ ██║█████╗  ██║        ██║   ██║     \n"
    " ██║███╗██║██╔══╝  ██║        ██║   ██║     \n"
    " ╚███╔███╔╝███████╗╚██████╗   ██║   ███████╗\n"
    "  ╚══╝╚══╝ ╚══════╝ ╚═════╝   ╚═╝   ╚══════╝\n"
    "\033[0m"
    " \033[1;32m[v-0.2 Installer]\033[0m Ultra-Optimized NOCEF Engine & C++20 Gallery\n\n";
}

static std::string sh_quote(std::string_view s) {
  std::string o;
  o.reserve(s.size() + 8);
  o.push_back('\'');
  for (char c : s) {
    if (c == '\'') o += "'\\''";
    else o.push_back(c);
  }
  o.push_back('\'');
  return o;
}

static int run_cmd(const std::string& cmd) {
  return std::system(cmd.c_str());
}

static bool download_file(const std::string& url, const fs::path& dest) {
  const std::string cmd =
    "curl -fL -A 'wectl-installer/0.2' --progress-bar --retry 3 " +
    sh_quote(url) + " -o " + sh_quote(dest.string());
  return run_cmd(cmd) == 0;
}

#ifndef INSTALL_PREBUILT
static std::string select_cpu_flags() {
  std::cout << "\nSelect CPU optimization profile for compilation:\n"
            << "  Universal / Legacy (-O2 -march=x86-64)\n"
            << "      -> Intel Core i3/i5/i7 1st-3rd Gen (e.g. i3-3220), older Pentium/Celeron\n"
            << "      -> AMD FX / Phenom / Athlon (pre-Ryzen)\n"
            << "  Modern Standard    (-O3 -march=x86-64-v3)\n"
            << "      -> Intel Core 4th-14th Gen (e.g. i5-12400 / i5-13500HX) & Core Ultra\n"
            << "      -> AMD Ryzen 1000 - 5000 Series\n"
            << "  Latest Gen AVX-512 (-O3 -march=x86-64-v4)\n"
            << "      -> AMD Ryzen 7000 & 9000 Series (Zen 4 / Zen 5)\n"
            << "      -> Intel Xeon Scalable (Skylake-SP and newer)\n"
            << "  Native Current PC  (-O3 -march=native)\n"
            << "      -> Maximum speed tuned strictly for THIS exact CPU\n"
            << "Choice [1-4, default=1]: ";
  std::cout.flush();

  if (!isatty(STDIN_FILENO)) {
    std::cout << "1 (non-interactive fallback)\n";
    return "-std=c++20 -fmodules-ts -O2 -march=x86-64 -fno-rtti -pthread";
  }

  std::string choice;
  std::getline(std::cin, choice);
  while (!choice.empty() && (choice.front() == ' ' || choice.front() == '\t')) {
    choice.erase(choice.begin());
  }

  if (choice == "2") {
    std::cout << "-> Selected: x86-64-v3 (-O3)\n";
    return "-std=c++20 -fmodules-ts -O3 -march=x86-64-v3 -fno-rtti -pthread";
  }
  if (choice == "3") {
    std::cout << "-> Selected: x86-64-v4 (-O3)\n";
    return "-std=c++20 -fmodules-ts -O3 -march=x86-64-v4 -fno-rtti -pthread";
  }
  if (choice == "4") {
    std::cout << "-> Selected: native (-O3)\n";
    return "-std=c++20 -fmodules-ts -O3 -march=native -fno-rtti -pthread";
  }

  std::cout << "-> Selected: Universal x86-64 (-O2)\n";
  return "-std=c++20 -fmodules-ts -O2 -march=x86-64 -fno-rtti -pthread";
}
#endif

static std::string hypr_ipc(std::string_view cmd) {
  const char* his = std::getenv("HYPRLAND_INSTANCE_SIGNATURE");
  const char* xdg = std::getenv("XDG_RUNTIME_DIR");
  if (!his || !*his || !xdg || !*xdg) return {};

  int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if (fd < 0) return {};

  sockaddr_un addr{};
  addr.sun_family = AF_UNIX;
  std::snprintf(addr.sun_path, sizeof(addr.sun_path), "%s/hypr/%s/.socket.sock", xdg, his);
  if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
    close(fd);
    return {};
  }
  write(fd, cmd.data(), cmd.size());
  std::string out;
  out.reserve(512);
  std::array<char, 512> buf{};
  ssize_t n;
  while ((n = read(fd, buf.data(), buf.size())) > 0) {
    out.append(buf.data(), static_cast<size_t>(n));
  }
  close(fd);
  return out;
}

static void cache_display_profile(const fs::path& state_dir) {
  std::string mon = "eDP-1";
  std::string res = "1920x1080";
  int max_hz = 60;

  const std::string j = hypr_ipc("j/monitors");
  auto get_str = [&](std::string_view k) -> std::string {
    auto p = j.find("\"" + std::string(k) + "\":");
    if (p == std::string::npos) return {};
    p = j.find('"', p + k.size() + 3);
    if (p == std::string::npos) return {};
    auto e = j.find('"', p + 1);
    return (e == std::string::npos) ? std::string{} : j.substr(p + 1, e - p - 1);
  };
  auto get_num = [&](std::string_view k) -> double {
    auto p = j.find("\"" + std::string(k) + "\":");
    if (p == std::string::npos) return 0.0;
    p += k.size() + 3;
    while (p < j.size() && (j[p] == ' ' || j[p] == ':')) ++p;
    return std::atof(j.c_str() + p);
  };

  const std::string m = get_str("name");
  const int w = static_cast<int>(get_num("width"));
  const int h = static_cast<int>(get_num("height"));
  const int hz = static_cast<int>(get_num("refreshRate") + 0.5);

  if (!m.empty()) mon = m;
  if (w > 0 && h > 0) res = std::to_string(w) + "x" + std::to_string(h);
  if (hz >= 15 && hz <= 1000) max_hz = hz;

  fs::create_directories(state_dir);
  std::ofstream out(state_dir / "hardware.env", std::ios::trunc);
  out << "MONITOR=" << mon << "\nRESOLUTION=" << res << "\nMAX_HZ=" << max_hz << "\n";
  std::cout << "[HW] Display cached: " << mon << " (" << res << " @ " << max_hz << "Hz)\n";
}

int main(int argc, char** argv) {
  print_banner();
  const char* home_env = std::getenv("HOME");
  const std::string home = home_env ? home_env : "/tmp";
  const fs::path target_dir = (argc > 1) ? fs::path(*(argv + 1)) : (fs::path(home) / "wectl");

  fs::path self_path;
  {
    std::array<char, 4096> exe_buf{};
    const ssize_t len = readlink("/proc/self/exe", exe_buf.data(), exe_buf.size() - 1);
    if (len > 0) self_path = fs::path(std::string_view(exe_buf.data(), static_cast<size_t>(len)));
  }

  const fs::path tmp_dir = fs::temp_directory_path() / ("wectl_inst_" + std::to_string(getpid()));
  fs::create_directories(tmp_dir);

  const std::string gh_dl = std::string("https://github.") + "com/ltwtd/wectl/" + "releases/download";
  const std::string engine_url  = gh_dl + "/assets/01_lwe-engine-native-full.tar.zst";
  const std::string scene_url   = gh_dl + "/assets/02_default-scene-blackhole-4k.tar.zst";
  const std::string src_rel_url = gh_dl + "/v-0.2/wectl-src.tar.zst";
  const std::string bin_rel_url = gh_dl + "/v-0.2/wectl-bin-x86_64.tar.zst";

  std::cout << "[1/4] Installing system runtime packages via pacman...\n";
#ifdef INSTALL_PREBUILT
  const std::string base_deps = "ffmpeg mpv sdl2-compat lz4 glew glm wayland procps-ng xdg-utils libjxl libplacebo sndio curl zstd psmisc";
#else
  const std::string base_deps = "ffmpeg mpv sdl2-compat lz4 glew glm wayland procps-ng xdg-utils gcc libjxl libplacebo sndio curl zstd psmisc";
#endif
  if (run_cmd("sudo pacman -S --needed --noconfirm " + base_deps) != 0) {
    std::cerr << "Error: Failed to install required packages via pacman.\n";
    fs::remove_all(tmp_dir);
    return 1;
  }

  std::cout << "[2/4] Deploying ultra-optimized NOCEF engine & default 4K scene into " << target_dir.string() << "...\n";
  fs::create_directories(target_dir / "bin");
  fs::create_directories(target_dir / "state");
  fs::create_directories(target_dir / "wallpapers" / "scenes");
  fs::create_directories(target_dir / "wallpapers" / "scenes_hidden");
  fs::create_directories(target_dir / "wallpapers" / "vids");
  fs::create_directories(target_dir / "wallpapers" / "vids_hidden");
  fs::create_directories(target_dir / "wallpapers" / "photos");
  fs::create_directories(target_dir / "wallpapers" / "photos_hidden");

  {
    const fs::path arc = tmp_dir / "engine.tar.zst";
    if (!download_file(engine_url, arc) ||
        run_cmd("tar -C " + sh_quote(target_dir.string()) + " --zstd -xf " + sh_quote(arc.string())) != 0) {
      std::cerr << "Error: Failed to download or extract NOCEF engine.\n";
      fs::remove_all(tmp_dir);
      return 1;
    }
    fs::remove(arc);
  }

  {
    const fs::path arc = tmp_dir / "scene.tar.zst";
    if (!download_file(scene_url, arc) ||
        run_cmd("tar -C " + sh_quote((target_dir / "wallpapers" / "scenes").string()) + " --zstd -xf " + sh_quote(arc.string())) != 0) {
      std::cerr << "Error: Failed to download or extract default 4K scene.\n";
      fs::remove_all(tmp_dir);
      return 1;
    }
    fs::remove(arc);
    std::ofstream(target_dir / "state" / "current") << "scene:4K SCI-FI Black Hole\n";
    std::ofstream(target_dir / "state" / "fps") << "60\n";
    std::ofstream(target_dir / "state" / "scale") << "fill\n";
    std::ofstream(target_dir / "state" / "parallax") << "1\n";
  }

#ifdef INSTALL_PREBUILT
  std::cout << "[3/4] Installing prebuilt wectl binary...\n";
  {
    const fs::path bin_arc = tmp_dir / "wectl-bin.tar.zst";
    if (!download_file(bin_rel_url, bin_arc) ||
        run_cmd("tar -C " + sh_quote(target_dir.string()) + " --zstd -xf " + sh_quote(bin_arc.string())) != 0) {
      std::cerr << "Error: Failed to download or extract prebuilt wectl binary.\n";
      fs::remove_all(tmp_dir);
      return 1;
    }
  }
#else
  std::cout << "[3/4] Compiling 7 C++20 modules...\n";
  {
    const std::string flags = select_cpu_flags();
    const fs::path src_arc = tmp_dir / "src.tar.zst";
    const fs::path bdir = tmp_dir / "build";
    fs::create_directories(bdir);
    if (!download_file(src_rel_url, src_arc) ||
        run_cmd("tar -C " + sh_quote(bdir.string()) + " --zstd -xf " + sh_quote(src_arc.string())) != 0) {
      std::cerr << "Error: Failed to download or extract wectl sources.\n";
      fs::remove_all(tmp_dir);
      return 1;
    }

    const std::string out_bin = (target_dir / "wectl").string();
    const std::string cmd =
      "cd " + sh_quote(bdir.string()) + " && "
      "g++ " + flags + " -c modules/banner.cppm -o banner.o && "
      "g++ " + flags + " -c modules/core.cppm -o core.o && "
      "g++ " + flags + " -c modules/ipc.cppm -o ipc.o && "
      "g++ " + flags + " -c modules/render.cppm -o render.o && "
      "g++ " + flags + " -c modules/ui.cppm -o ui.o && "
      "g++ " + flags + " -c modules/server.cppm -o server.o && "
      "g++ " + flags + " -c modules/menu.cppm -o menu.o && "
      "g++ " + flags + " -c main.cpp -o main.o && "
      "g++ " + flags + " banner.o core.o ipc.o render.o ui.o server.o menu.o main.o -o " + sh_quote(out_bin) + " && "
      "strip -s " + sh_quote(out_bin);

    if (run_cmd(cmd) != 0) {
      std::cerr << "Error: Compilation failed.\n";
      fs::remove_all(tmp_dir);
      return 1;
    }
  }
#endif

  run_cmd("chmod +x " + sh_quote((target_dir / "wectl").string()) + " " + sh_quote((target_dir / "bin" / "linux-wallpaperengine").string()) + " 2>/dev/null || true");
  cache_display_profile(target_dir / "state");

  const fs::path local_bin = fs::path(home) / ".local" / "bin";
  fs::create_directories(local_bin);
  std::error_code ec;
  fs::remove(local_bin / "wectl", ec);
  fs::create_symlink(target_dir / "wectl", local_bin / "wectl", ec);

  std::cout << "[4/4] Enabling wectl.service & wiping temporary files...\n";
  const fs::path unit_dir = fs::path(home) / ".config" / "systemd" / "user";
  fs::create_directories(unit_dir);
  {
    std::ofstream unit(unit_dir / "wectl.service", std::ios::trunc);
    unit << "[Unit]\nDescription=Pure C++20 Wallpaper Engine Gallery Daemon (Hyprland)\n"
         << "After=default.target\nStartLimitIntervalSec=0\n\n"
         << "[Service]\nType=simple\nPassEnvironment=WAYLAND_DISPLAY XDG_RUNTIME_DIR HYPRLAND_INSTANCE_SIGNATURE XDG_CURRENT_DESKTOP\n"
         << "WorkingDirectory=" << target_dir.string() << "\n"
         << "Environment=\"PATH=" << (target_dir / "bin").string() << ":" << local_bin.string() << ":/usr/local/bin:/usr/bin:/bin\"\n"
         << "Environment=\"LD_LIBRARY_PATH=" << (target_dir / "lib").string() << "\"\n"
         << "Environment=\"XDG_SESSION_TYPE=wayland\"\n"
         << "ExecStartPre=/bin/sh -c 'until systemctl --user show-environment | grep -q \"HYPRLAND_INSTANCE_SIGNATURE=\"; do sleep 0.2; done; sleep 0.5'\n"
         << "ExecStart=" << (target_dir / "wectl").string() << " daemon\n"
         << "Restart=on-failure\nRestartSec=1\n\n[Install]\nWantedBy=default.target\n";
  }

  run_cmd("systemctl --user import-environment WAYLAND_DISPLAY XDG_RUNTIME_DIR HYPRLAND_INSTANCE_SIGNATURE PATH >/dev/null 2>&1 || true");
  run_cmd("systemctl --user daemon-reload >/dev/null 2>&1");
  run_cmd("systemctl --user reset-failed wectl.service >/dev/null 2>&1 || true");
  run_cmd("systemctl --user enable --now wectl.service >/dev/null 2>&1");
  run_cmd("systemctl --user restart wectl.service >/dev/null 2>&1");

  fs::remove_all(tmp_dir, ec);
  if (!self_path.empty() && fs::exists(self_path, ec)) {
    fs::remove(self_path, ec);
  }

  std::cout << "\nDone! Portable installation ready in: " << target_dir.string() << "\n"
            << "Commands: wectl up | wectl status | wectl stop | wectl uninstall\n";
  return 0;
}
