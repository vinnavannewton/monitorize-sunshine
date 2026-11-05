/**
 * @file src/platform/linux/monitorize_input_mapping.h
 * @brief Isolated desktop-session native input mapping worker.
 */
#pragma once
#include "src/monitorize_control.h"

#include <cstdlib>
#include <gio/gio.h>
#include <string>

namespace platf::virtualhid {
  /** @brief Bind Monitorize devices to the exact capture output. @param profile Owned device profile. @param kind Touch or pen. @return Whether native mapping succeeded. */
  inline bool bind_monitorize_input(const lvh::DeviceProfile &profile, const char *kind) {
    const char *slot = std::getenv("MONITORIZE_INPUT_INSTANCE");
    if (!slot) {
      return true;
    }
    const auto target = monitorize_control::current_target();
    const auto output = target ? target->output_name : monitorize_control::environment("MONITORIZE_CAPTURE_OUTPUT");
    if (output.empty()) {
      return false;
    }
    const std::string vendor = std::to_string(profile.vendor_id);
    const std::string product = std::to_string(profile.product_id);
    static const char script[] = R"MZPY(import json, os, subprocess, sys, time
output, kind, vendor, product, name = sys.argv[1:]
os.environ['XDG_CONFIG_HOME'] = os.environ.get('MONITORIZE_DESKTOP_CONFIG_HOME', os.path.expanduser('~/.config'))
def run(*args):
    return subprocess.run(args, capture_output=True, text=True, check=True, timeout=2).stdout
try:
    desktop = os.environ.get('XDG_CURRENT_DESKTOP', '').lower()
    if 'kde' in desktop or 'plasma' in desktop:
        import dbus
        bus = dbus.SessionBus()
        props = 'org.freedesktop.DBus.Properties'
        manager = dbus.Interface(bus.get_object('org.kde.KWin', '/org/kde/KWin/InputDevice'), props)
        deadline = time.monotonic() + 2
        while True:
            found = []
            for event in manager.Get('org.kde.KWin.InputDeviceManager', 'devicesSysNames', timeout=1):
                device = dbus.Interface(bus.get_object('org.kde.KWin', '/org/kde/KWin/InputDevice/' + str(event)), props)
                values = device.GetAll('org.kde.KWin.InputDevice', timeout=1)
                if str(values.get('name')) == name and int(values.get('vendor', 0)) == int(vendor) and int(values.get('product', 0)) == int(product):
                    found.append(device)
            if found:
                for device in found:
                    device.Set('org.kde.KWin.InputDevice', 'outputName', output, timeout=1)
                    if str(device.Get('org.kde.KWin.InputDevice', 'outputName', timeout=1)) != output:
                        raise RuntimeError('KWin output binding was not accepted')
                break
            if time.monotonic() > deadline:
                raise RuntimeError('KWin input device was not discovered')
            time.sleep(.05)
    elif 'gnome' in desktop:
        import dbus
        from gi.repository import Gio
        bus = dbus.SessionBus()
        state = dbus.Interface(bus.get_object('org.gnome.Mutter.DisplayConfig', '/org/gnome/Mutter/DisplayConfig'), 'org.gnome.Mutter.DisplayConfig').GetCurrentState(timeout=2)
        matches = [m for m in state[1] if str(m[0][0]) == output]
        if len(matches) != 1:
            raise RuntimeError('GNOME connector is ambiguous')
        edid = [str(x) for x in matches[0][0][1:4]]
        if sum([str(x) for x in m[0][1:4]] == edid for m in state[1]) != 1:
            raise RuntimeError('GNOME output EDID is ambiguous')
        schema, group = ('touchscreen', 'touchscreens') if kind == 'touch' else ('tablet', 'tablets')
        settings = Gio.Settings.new_with_path('org.gnome.desktop.peripherals.' + schema, '/org/gnome/desktop/peripherals/%s/%04x:%04x/' % (group, int(vendor), int(product)))
        if not settings.set_strv('output', edid):
            raise RuntimeError('GNOME output setting is not writable')
        Gio.Settings.sync()
        from pathlib import Path
        logical = [l for l in state[2] if any(str(spec[0]) == output for spec in l[5])]
        if len(logical) != 1:
            raise RuntimeError('GNOME logical output is ambiguous')
        mapper = dbus.Interface(bus.get_object('org.gnome.Mutter.InputMapping', '/org/gnome/Mutter/InputMapping'), 'org.gnome.Mutter.InputMapping')
        nodes = [str(p) for p in Path('/sys/class/input').glob('event*') if (p / 'device/name').read_text().strip() == name]
        if not nodes:
            raise RuntimeError('GNOME input node unavailable')
        for node in nodes:
            rect = mapper.GetDeviceMapping('/dev/input/' + Path(node).name, timeout=2)
            if int(rect[0]) != int(logical[0][0]) or int(rect[1]) != int(logical[0][1]):
                raise RuntimeError('GNOME input mapping verification failed')
    elif os.environ.get('HYPRLAND_INSTANCE_SIGNATURE'):
        devices = json.loads(run('hyprctl', '-j', 'devices'))
        candidates = [d['name'] for category in ('touch', 'tablets') for d in devices.get(category, []) if d.get('name', '').lower() == name.lower().replace(' ', '-')]
        if len(candidates) != 1:
            raise RuntimeError('Hyprland device is ambiguous')
        device = candidates[0]
        try:
            response = run('hyprctl', 'eval', 'hl.device({ name = %s, output = %s })' % (json.dumps(device), json.dumps(output)))
        except subprocess.CalledProcessError:
            response = run('hyprctl', 'keyword', 'device[%s]:output' % device, output)
        if 'error' in response.lower():
            raise RuntimeError('Hyprland rejected input binding')
    elif os.environ.get('SWAYSOCK'):
        devices = json.loads(run('swaymsg', '-r', '-t', 'get_inputs'))
        found = [d['identifier'] for d in devices if d.get('name') == name and d.get('vendor') == int(vendor) and d.get('product') == int(product)]
        if len(found) != 1:
            raise RuntimeError('Sway device is ambiguous')
        response = json.loads(run('swaymsg', '-r', 'input', found[0], 'map_to_output', output))
        if not response or not all(x.get('success') for x in response):
            raise RuntimeError('Sway rejected input binding')
    else:
        raise RuntimeError('No isolated native mapping API for this desktop')
    print('native')
except Exception as error:
    print('mouse: ' + str(error))
    sys.exit(1)
)MZPY";
    const gchar *argv[] = {"/usr/bin/timeout", "6", "/usr/bin/python3", "-c", script, output.c_str(), kind, vendor.c_str(), product.c_str(), profile.name.c_str(), nullptr};
    gchar *out = nullptr;
    gint status = -1;
    const bool spawned = g_spawn_sync(nullptr, const_cast<gchar **>(argv), nullptr, G_SPAWN_DEFAULT, nullptr, nullptr, &out, nullptr, &status, nullptr);
    const bool mapped = spawned && status == 0;
    if (!mapped) {
      BOOST_LOG(warning) << "Monitorize " << kind << " input uses mouse emulation; native gestures/pressure unavailable: " << (out ? out : "mapping worker unavailable");
    }
    g_free(out);
    return mapped;
  }
}  // namespace platf::virtualhid
