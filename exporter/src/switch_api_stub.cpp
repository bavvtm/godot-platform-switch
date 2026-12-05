#include "switch_api_stub.h"

namespace godot {

SwitchAPI *SwitchAPI::singleton = nullptr;

void SwitchAPI::_bind_methods() {
	BIND_ENUM_CONSTANT(KEYBOARD_PRESET_DEFAULT);
	BIND_ENUM_CONSTANT(KEYBOARD_PRESET_PASSWORD);
	BIND_ENUM_CONSTANT(KEYBOARD_PRESET_USERNAME);
	BIND_ENUM_CONSTANT(KEYBOARD_PRESET_NUMPAD);

	ClassDB::bind_method(
	    D_METHOD("show_keyboard", "header_text", "sub_text", "guide_text", "initial_text", "max_length", "preset"),
	    &SwitchAPI::show_keyboard,
	    DEFVAL(""),
	    DEFVAL(""),
	    DEFVAL(""),
	    DEFVAL(""),
	    DEFVAL(32),
	    DEFVAL(KEYBOARD_PRESET_DEFAULT));

	ClassDB::bind_method(D_METHOD("get_active_user_id"), &SwitchAPI::get_active_user_id);
	ClassDB::bind_method(D_METHOD("get_active_user_nickname"), &SwitchAPI::get_active_user_nickname);
	ClassDB::bind_method(D_METHOD("show_select_user", "show_skip_button"), &SwitchAPI::show_select_user, DEFVAL(false));
	ADD_SIGNAL(MethodInfo("user_changed", PropertyInfo(Variant::STRING, "user_id"), PropertyInfo(Variant::STRING, "nickname")));

	ClassDB::bind_method(D_METHOD("is_docked"), &SwitchAPI::is_docked);
	ClassDB::bind_method(D_METHOD("get_firmware_version"), &SwitchAPI::get_firmware_version);
}

String SwitchAPI::show_keyboard(const String &p_header, const String &p_sub, const String &p_guide, const String &p_initial, int p_max_len, KeyboardPreset p_preset) {
	return p_initial;
}

String SwitchAPI::get_active_user_id() const {
	return String();
}

String SwitchAPI::get_active_user_nickname() const {
	return String();
}

bool SwitchAPI::show_select_user(bool p_show_skip_button) {
	return false;
}

bool SwitchAPI::is_docked() const {
	return false;
}

String SwitchAPI::get_firmware_version() const {
	return String();
}

SwitchAPI::SwitchAPI() {
	singleton = this;
}

SwitchAPI::~SwitchAPI() {
	singleton = nullptr;
}

} // namespace godot
