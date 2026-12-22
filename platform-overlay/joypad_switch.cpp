#include "joypad_switch.h"
#include "switch_wrap.h"

#include "core/math/math_defs.h"
#include "core/os/os.h"

static constexpr u64 pad_ids[JOYPADS_MAX] = {
	(1ull << HidNpadIdType_No1) | (1ull << HidNpadIdType_Handheld),
	(1ull << HidNpadIdType_No2),
	(1ull << HidNpadIdType_No3),
	(1ull << HidNpadIdType_No4),
	(1ull << HidNpadIdType_No5),
	(1ull << HidNpadIdType_No6),
	(1ull << HidNpadIdType_No7),
	(1ull << HidNpadIdType_No8),
};

void JoypadSwitch::_init_pad() {
	// Switch Joypad to Godot JoyButton map
	button_map[HidNpadButton_B] = JoyButton::A;
	button_map[HidNpadButton_A] = JoyButton::B;
	button_map[HidNpadButton_Y] = JoyButton::X;
	button_map[HidNpadButton_X] = JoyButton::Y;
	button_map[HidNpadButton_L] = JoyButton::LEFT_SHOULDER;
	button_map[HidNpadButton_R] = JoyButton::RIGHT_SHOULDER;
	button_map[HidNpadButton_StickL] = JoyButton::LEFT_STICK;
	button_map[HidNpadButton_StickR] = JoyButton::RIGHT_STICK;
	button_map[HidNpadButton_Minus] = JoyButton::BACK;
	button_map[HidNpadButton_Plus] = JoyButton::START;
	button_map[HidNpadButton_Up] = JoyButton::DPAD_UP;
	button_map[HidNpadButton_Down] = JoyButton::DPAD_DOWN;
	button_map[HidNpadButton_Left] = JoyButton::DPAD_LEFT;
	button_map[HidNpadButton_Right] = JoyButton::DPAD_RIGHT;
	button_map[HidNpadButton_LeftSL] = JoyButton::PADDLE1;
	button_map[HidNpadButton_LeftSR] = JoyButton::PADDLE2;
	button_map[HidNpadButton_RightSL] = JoyButton::PADDLE3;
	button_map[HidNpadButton_RightSR] = JoyButton::PADDLE4;
}

void JoypadSwitch::_init_vibration(int p_index) {
	bool is_handheld = padIsHandheld(&pads[p_index]);
	u32 pad_id = is_handheld ? HidNpadIdType_Handheld : (HidNpadIdType_No1 + p_index);
	u32 pad_style = is_handheld ? (u32)HidNpadStyleTag_NpadHandheld : padGetStyleSet(&pads[p_index]);

	if (active_pad_id[p_index] == pad_id && active_pad_style[p_index] == pad_style && vibration_handle_count[p_index] > 0) {
		return;
	}

	_stop_vibration(p_index);

	active_pad_id[p_index] = pad_id;
	active_pad_style[p_index] = pad_style;

	Result rc = hidInitializeVibrationDevices(vibration_handles[p_index], 2, (HidNpadIdType)pad_id, (HidNpadStyleTag)pad_style);
	if (R_SUCCEEDED(rc)) {
		vibration_handle_count[p_index] = 2;
	} else {
		vibration_handle_count[p_index] = 0;
		TRACE("hidInitializeVibrationDevices failed for pad %d (style=0x%x): 0x%x", p_index, pad_style, rc);
	}
}

void JoypadSwitch::_stop_vibration(int p_index) {
	if (is_vibrating[p_index]) {
		_send_vibration(p_index, 0.0f, 0.0f);
	}

	is_vibrating[p_index] = false;
	last_vibration_timestamp[p_index] = 0;
}

void JoypadSwitch::_send_vibration(int p_index, float p_low, float p_high) {
	if (vibration_handle_count[p_index] <= 0) {
		return;
	}

	HidVibrationValue vals[2] = {};
	for (int i = 0; i < vibration_handle_count[p_index]; i++) {
		vals[i].amp_low = CLAMP(p_low, 0.0f, 1.0f);
		vals[i].freq_low = 160.0f; // 160hz
		vals[i].amp_high = CLAMP(p_high, 0.0f, 1.0f);
		vals[i].freq_high = 320.0f; // 320hz
	}

	hidSendVibrationValues(vibration_handles[p_index], vals, vibration_handle_count[p_index]);
}

void JoypadSwitch::_init_sixaxis(int p_index) {
	bool is_handheld = padIsHandheld(&pads[p_index]);
	u32 pad_id = is_handheld ? HidNpadIdType_Handheld : (HidNpadIdType_No1 + p_index);
	u32 pad_style = is_handheld ? (u32)HidNpadStyleTag_NpadHandheld : padGetStyleSet(&pads[p_index]);

	if (sixaxis_pad_id[p_index] == pad_id && sixaxis_pad_style[p_index] == pad_style && sixaxis_handle_count[p_index] > 0) {
		return;
	}

	_stop_sixaxis(p_index);

	sixaxis_pad_id[p_index] = pad_id;
	sixaxis_pad_style[p_index] = pad_style;

	int expected_count = (!is_handheld && (pad_style & HidNpadStyleTag_NpadJoyDual)) ? 2 : 1;
	Result rc = hidGetSixAxisSensorHandles(sixaxis_handles[p_index], expected_count, (HidNpadIdType)pad_id, (HidNpadStyleTag)pad_style);
	if (R_SUCCEEDED(rc)) {
		sixaxis_handle_count[p_index] = expected_count;
		for (int i = 0; i < expected_count; i++) {
			hidStartSixAxisSensor(sixaxis_handles[p_index][i]);
		}
	} else {
		sixaxis_handle_count[p_index] = 0;
		TRACE("hidGetSixAxisSensorHandles failed for pad %d (style=0x%x): 0x%x", p_index, pad_style, rc);
	}
}

void JoypadSwitch::_stop_sixaxis(int p_index) {
	for (int i = 0; i < sixaxis_handle_count[p_index]; i++) {
		hidStopSixAxisSensor(sixaxis_handles[p_index][i]);
	}

	sixaxis_handle_count[p_index] = 0;
	sixaxis_pad_id[p_index] = 0;
	sixaxis_pad_style[p_index] = 0;
}

Error JoypadSwitch::initialize() {
	input = Input::get_singleton();
	ERR_FAIL_NULL_V(input, ERR_UNCONFIGURED);

	if (button_map.is_empty()) {
		_init_pad();
	}

	padConfigureInput(JOYPADS_MAX, HidNpadStyleSet_NpadStandard);

	for (int i = 0; i < JOYPADS_MAX; i++) {
		padInitializeWithMask(&pads[i], pad_ids[i]);
		connected[i] = false;
	}

	return OK;
}

void JoypadSwitch::process_pad() {
	if (!input) {
		return;
	}

	for (int index = 0; index < JOYPADS_MAX; index++) {
		padUpdate(&pads[index]);

		bool is_connected = padIsConnected(&pads[index]);
		if (is_connected != connected[index]) {
			connected[index] = is_connected;
			prev_buttons[index] = 0;
			if (is_connected) {
				TRACE("Joypad %d connected (handheld=%d, style=0x%x)",
				    index, padIsHandheld(&pads[index]) ? 1 : 0, padGetStyleSet(&pads[index]));
				input->joy_connection_changed(index, true, "Nintendo Switch Controller", "__SWITCH_GAMEPAD__");
			} else {
				TRACE("Joypad %d disconnected", index);
				input->joy_connection_changed(index, false, "");
			}
		}

		if (!is_connected) {
			if (vibration_handle_count[index] > 0) {
				_stop_vibration(index);
				vibration_handle_count[index] = 0;
				active_pad_id[index] = 0;
				active_pad_style[index] = 0;
			}

			if (sixaxis_handle_count[index] > 0) {
				_stop_sixaxis(index);
			}

			continue;
		}

		// vibration
		_init_vibration(index);

		// sixaxis
		_init_sixaxis(index);

		// analog sticks
		HidAnalogStickState l_stick = padGetStickPos(&pads[index], 0);
		HidAnalogStickState r_stick = padGetStickPos(&pads[index], 1);

		input->joy_axis(index, JoyAxis::LEFT_X, CLAMP(l_stick.x / 32767.0f, -1.0f, 1.0f));
		input->joy_axis(index, JoyAxis::LEFT_Y, CLAMP(-l_stick.y / 32767.0f, -1.0f, 1.0f));
		input->joy_axis(index, JoyAxis::RIGHT_X, CLAMP(r_stick.x / 32767.0f, -1.0f, 1.0f));
		input->joy_axis(index, JoyAxis::RIGHT_Y, CLAMP(-r_stick.y / 32767.0f, -1.0f, 1.0f));

		u64 held = padGetButtons(&pads[index]);
		u64 changed = held ^ prev_buttons[index];
		prev_buttons[index] = held;

		if (changed != 0) {
			for (const KeyValue<HidNpadButton, JoyButton> &E : button_map) {
				if (changed & E.key) {
					bool is_pressed = (held & E.key) != 0;
					input->joy_button(index, E.value, is_pressed);
				}
			}

			// ZL / ZR trigger axes
			if (changed & HidNpadButton_ZL) {
				input->joy_axis(index, JoyAxis::TRIGGER_LEFT, (held & HidNpadButton_ZL) ? 1.0f : 0.0f);
			}
			if (changed & HidNpadButton_ZR) {
				input->joy_axis(index, JoyAxis::TRIGGER_RIGHT, (held & HidNpadButton_ZR) ? 1.0f : 0.0f);
			}
		}
	}
}

void JoypadSwitch::reset_pad_state() {
	if (!input) {
		return;
	}

	for (int index = 0; index < JOYPADS_MAX; index++) {
		if (!connected[index]) {
			prev_buttons[index] = 0;
			continue;
		}

		if (prev_buttons[index] != 0) {
			for (const KeyValue<HidNpadButton, JoyButton> &E : button_map) {
				if (prev_buttons[index] & E.key) {
					input->joy_button(index, E.value, false);
				}
			}

			// zl zr
			if (prev_buttons[index] & HidNpadButton_ZL) {
				input->joy_axis(index, JoyAxis::TRIGGER_LEFT, 0.0f);
			}
			if (prev_buttons[index] & HidNpadButton_ZR) {
				input->joy_axis(index, JoyAxis::TRIGGER_RIGHT, 0.0f);
			}

			prev_buttons[index] = 0;
		}

		// centered analog
		input->joy_axis(index, JoyAxis::LEFT_X, 0.0f);
		input->joy_axis(index, JoyAxis::LEFT_Y, 0.0f);
		input->joy_axis(index, JoyAxis::RIGHT_X, 0.0f);
		input->joy_axis(index, JoyAxis::RIGHT_Y, 0.0f);
	}
}

void JoypadSwitch::process_vibration() {
	if (!input) {
		return;
	}

	for (int index = 0; index < JOYPADS_MAX; index++) {
		if (!connected[index] || vibration_handle_count[index] <= 0) {
			continue;
		}

		Vector2 strength = input->get_joy_vibration_strength(index);
		if (strength.x <= 0.0f && strength.y <= 0.0f) {
			if (is_vibrating[index]) {
				_stop_vibration(index);
			}

			continue;
		}

		uint64_t timestamp = input->get_joy_vibration_timestamp(index);
		float duration = input->get_joy_vibration_duration(index);

		if (duration > 0.0f) {
			uint64_t now_usec = OS::get_singleton()->get_ticks_usec();
			if (now_usec >= timestamp && (now_usec - timestamp) >= (uint64_t)(duration * 1000000.0)) {
				input->stop_joy_vibration(index);
				_stop_vibration(index);
				continue;
			}
		}

		if (timestamp != last_vibration_timestamp[index] || !is_vibrating[index]) {
			last_vibration_timestamp[index] = timestamp;
			is_vibrating[index] = true;

			_send_vibration(index, strength.y, strength.x);
		}
	}
}

void JoypadSwitch::reset_vibration() {
	if (!input) {
		return;
	}

	for (int index = 0; index < JOYPADS_MAX; index++) {
		_stop_vibration(index);
	}
}

void JoypadSwitch::process_sixaxis() {
	if (!input) {
		return;
	}

	for (int index = 0; index < JOYPADS_MAX; index++) {
		if (!connected[index] || sixaxis_handle_count[index] <= 0) {
			continue;
		}

		HidSixAxisSensorState states[16] = {};
		int count = hidGetSixAxisSensorStates(sixaxis_handles[index][0], states, 16);
		if (count > 0) {
			const HidSixAxisSensorState &latest = states[count - 1];

			// libnx: acceleration in G -> Godot: m/s^2 (* 9.80665)
			Vector3 accel(
			    latest.acceleration.x * 9.80665f,
			    latest.acceleration.y * 9.80665f,
			    latest.acceleration.z * 9.80665f);
			input->set_accelerometer(accel);
			input->set_gravity(accel);

			// libnx: angular_velocity in rev/s -> Godot: rad/s (* Math::TAU)
			Vector3 gyro(
			    latest.angular_velocity.x * Math::TAU,
			    latest.angular_velocity.y * Math::TAU,
			    latest.angular_velocity.z * Math::TAU);
			input->set_gyroscope(gyro);
		}

		break;
	}
}

void JoypadSwitch::reset_sixaxis() {
	for (int index = 0; index < JOYPADS_MAX; index++) {
		_stop_sixaxis(index);
	}

	if (input) {
		input->set_accelerometer(Vector3());
		input->set_gravity(Vector3());
		input->set_gyroscope(Vector3());
	}
}

JoypadSwitch::JoypadSwitch() {
	// Does nothing.
}

JoypadSwitch::~JoypadSwitch() {
	if (!input) {
		return;
	}

	for (int i = 0; i < JOYPADS_MAX; i++) {
		_stop_vibration(i);
		_stop_sixaxis(i);

		if (connected[i]) {
			input->joy_connection_changed(i, false, "");
			connected[i] = false;
		}
	}
}
