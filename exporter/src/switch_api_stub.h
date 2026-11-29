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
	static SwitchAPI *get_singleton() { return singleton; }

	String show_keyboard(
	    const String &p_header = "",
	    const String &p_sub = "",
	    const String &p_guide = "",
	    const String &p_initial = "",
	    int p_max_len = 32,
	    int p_preset = 0);

	bool is_docked() const;
	String get_firmware_version() const;

	SwitchAPI();
	~SwitchAPI();
};

} // namespace godot
