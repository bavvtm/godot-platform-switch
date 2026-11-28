#pragma once

#include "../switch_wrap.h"

#include "core/object/class_db.h"
#include "core/object/object.h"
#include "core/string/ustring.h"

class SwitchAPI : public Object {
	GDCLASS(SwitchAPI, Object);

	static SwitchAPI *singleton;

protected:
	static void _bind_methods();

public:
	static SwitchAPI *get_singleton() { return singleton; }

	String show_keyboard(
	    const String &p_header, const String &p_sub,
	    const String &p_guide, const String &p_initial,
	    int p_max_len, nx::KeyboardPreset p_preset);

	String get_active_user_id() const;
	String get_active_user_nickname() const;
	bool show_select_user(
	    bool p_show_skip_button = false);

	bool is_docked() const;
	String get_firmware_version() const;

	SwitchAPI();
	~SwitchAPI() { singleton = nullptr; }
};

VARIANT_ENUM_CAST(nx::KeyboardPreset);
