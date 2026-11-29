#include "switch_api_stub.h"

namespace godot {

SwitchAPI *SwitchAPI::singleton = nullptr;

void SwitchAPI::_bind_methods() {
	ClassDB::bind_method(
	    D_METHOD("show_keyboard", "header_text", "sub_text", "guide_text", "initial_text", "max_length", "preset"),
	    &SwitchAPI::show_keyboard,
	    DEFVAL(""),
	    DEFVAL(""),
	    DEFVAL(""),
	    DEFVAL(""),
	    DEFVAL(32),
	    DEFVAL(0));

	ClassDB::bind_method(D_METHOD("is_docked"), &SwitchAPI::is_docked);
	ClassDB::bind_method(D_METHOD("get_firmware_version"), &SwitchAPI::get_firmware_version);
}

String SwitchAPI::show_keyboard(const String &p_header, const String &p_sub, const String &p_guide, const String &p_initial, int p_max_len, int p_preset) {
	return p_initial;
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
