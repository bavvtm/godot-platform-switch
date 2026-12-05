#pragma once

#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string.hpp>

namespace godot {

class SwitchAPI : public Object {
	GDCLASS(SwitchAPI, Object);

	static SwitchAPI *singleton;

protected:
	static void _bind_methods();

public:
	enum KeyboardPreset {
		KEYBOARD_PRESET_DEFAULT = 0,
		KEYBOARD_PRESET_PASSWORD = 1,
		KEYBOARD_PRESET_USERNAME = 2,
		KEYBOARD_PRESET_NUMPAD = 3,
	};

	static SwitchAPI *get_singleton() { return singleton; }

	String show_keyboard(
	    const String &p_header = "",
	    const String &p_sub = "",
	    const String &p_guide = "",
	    const String &p_initial = "",
	    int p_max_len = 32,
	    KeyboardPreset p_preset = KEYBOARD_PRESET_DEFAULT);

	String get_active_user_id() const;
	String get_active_user_nickname() const;
	bool show_select_user(bool p_show_skip_button = false);

	bool is_docked() const;
	String get_firmware_version() const;

	SwitchAPI();
	~SwitchAPI();
};

} // namespace godot

VARIANT_ENUM_CAST(godot::SwitchAPI::KeyboardPreset);
