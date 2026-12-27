/**************************************************************************/
/*  sahm_vip_gate.cpp                                                     */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             SAHM ENGINE                                */
/*              Arabic-first mobile game engine, based on Godot           */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2026 Amr (Sahm Engine).                                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "sahm_vip_gate.h"

#include "core/crypto/crypto_core.h"
#include "core/io/json.h"
#include "core/object/callable_mp.h"
#include "core/os/os.h"
#include "core/os/time.h"
#include "editor/settings/editor_settings.h"
#include "scene/gui/box_container.h"
#include "scene/gui/button.h"
#include "scene/gui/center_container.h"
#include "scene/gui/color_rect.h"
#include "scene/gui/label.h"
#include "scene/gui/line_edit.h"
#include "scene/gui/margin_container.h"
#include "scene/gui/panel_container.h"
#include "scene/main/http_request.h"
#include "scene/resources/style_box_flat.h"

// Sahm VIP activation server. Change this one line after deploying the
// server in workspace/sahm-vip/server (see its README). The EditorSettings
// key "sahm/vip_server_url" can override it while testing a staging server.
static const char *SAHM_VIP_DEFAULT_SERVER_URL = "https://sahm-vip-server.vercel.app/api/activate";

// Set when a saved activation is cleared because the month ran out (or the
// activation predates expiry and has no stored end date), so the gate can
// explain why it is asking for a code again.
static bool sahm_vip_subscription_ended = false;
static bool sahm_vip_needs_reentry = false;

static Ref<StyleBoxFlat> _make_style(const Color &p_color, int p_radius) {
	Ref<StyleBoxFlat> style;
	style.instantiate();
	style->set_bg_color(p_color);
	style->set_corner_radius_all(p_radius);
	style->set_content_margin_all(16);
	return style;
}

String SahmVipGate::_device_id_hash() {
	String raw = OS::get_singleton()->get_unique_id();
	if (raw.is_empty()) {
		// Some platforms return no unique id. Generate one once and keep it in
		// EditorSettings so this install keeps the same identity.
		EditorSettings *es = EditorSettings::get_singleton();
		if (es && es->has_setting("sahm/vip_device_id")) {
			raw = String(es->get_setting("sahm/vip_device_id"));
		}
		if (raw.is_empty()) {
			raw = vformat("%d-%d-%d", OS::get_singleton()->get_ticks_usec(), OS::get_singleton()->get_process_id(), OS::get_singleton()->get_ticks_msec());
			if (es) {
				es->set_setting("sahm/vip_device_id", raw);
				es->save();
			}
		}
	}
	// Only the hash leaves the device, never the raw id.
	CharString utf8 = raw.utf8();
	unsigned char hash[32];
	CryptoCore::sha256((const uint8_t *)utf8.get_data(), utf8.length(), hash);
	String hex;
	for (int i = 0; i < 32; i++) {
		hex += vformat("%02x", hash[i]);
	}
	return hex;
}

String SahmVipGate::_normalize_code(const String &p_code) {
	String code = p_code.strip_edges().to_upper().replace(" ", "");
	return code;
}

bool SahmVipGate::is_activated() {
	EditorSettings *es = EditorSettings::get_singleton();
	if (!es || !es->has_setting("sahm/vip_activated") || !bool(es->get_setting("sahm/vip_activated"))) {
		return false;
	}
	if (!es->has_setting("sahm/vip_token") || String(es->get_setting("sahm/vip_token")).is_empty()) {
		return false;
	}
	// If the settings folder was copied to another device, ask again. The
	// server will refuse the code there because it is bound to device one.
	if (es->has_setting("sahm/vip_device") && String(es->get_setting("sahm/vip_device")) != _device_id_hash()) {
		return false;
	}
	// One month from first activation. expires_at is Unix seconds from the
	// server; Time::get_unix_time_from_system() is the C++ name (the script
	// name differs). Activations saved before expiry existed have no end
	// date: clear them so the same code is entered once more and the server
	// returns its real end date (counted from the first activation).
	const int64_t expires_at = es->has_setting("sahm/vip_expires_at") ? int64_t(es->get_setting("sahm/vip_expires_at")) : 0;
	const int64_t now = int64_t(Time::get_singleton()->get_unix_time_from_system());
	if (expires_at <= 0 || now >= expires_at) {
		sahm_vip_subscription_ended = expires_at > 0;
		sahm_vip_needs_reentry = expires_at <= 0;
		es->erase("sahm/vip_activated");
		es->erase("sahm/vip_token");
		es->erase("sahm/vip_expires_at");
		es->save();
		return false;
	}
	return true;
}

void SahmVipGate::show_if_needed(Node *p_parent) {
	if (!p_parent || is_activated()) {
		return;
	}
	if (p_parent->has_node(NodePath("SahmVipGate"))) {
		return;
	}
	SahmVipGate *gate = memnew(SahmVipGate);
	gate->set_name("SahmVipGate");
	p_parent->add_child(gate);
}

void SahmVipGate::_set_status(const String &p_text, bool p_is_error) {
	status_label->set_text(p_text);
	status_label->add_theme_color_override("font_color", p_is_error ? Color(1.0, 0.45, 0.45) : Color(0.75, 0.7, 0.95));
}

void SahmVipGate::_on_activate_pressed() {
	if (request_in_flight) {
		return;
	}
	const String code = _normalize_code(code_edit->get_text());
	if (code.length() < 10) {
		_set_status(String::utf8("اكتب الكود كاملاً زي ما وصلك، مثال: SAHM-XXXX-XXXX-XXXX"), true);
		return;
	}

	String url = SAHM_VIP_DEFAULT_SERVER_URL;
	EditorSettings *es = EditorSettings::get_singleton();
	if (es && es->has_setting("sahm/vip_server_url")) {
		const String override_url = String(es->get_setting("sahm/vip_server_url")).strip_edges();
		if (override_url.begins_with("https://")) {
			url = override_url;
		}
	}

	Dictionary body;
	body["code"] = code;
	body["device_id"] = _device_id_hash();
	body["app"] = "sahm-vip";

	Vector<String> headers;
	headers.push_back("Content-Type: application/json");

	request_in_flight = true;
	activate_button->set_disabled(true);
	_set_status(String::utf8("جاري التحقق من الكود..."), false);

	const Error err = http->request(url, headers, HTTPClient::METHOD_POST, JSON::stringify(body));
	if (err != OK) {
		request_in_flight = false;
		activate_button->set_disabled(false);
		_set_status(String::utf8("مش قادر أوصل للسيرفر. اتأكد من النت وجرّب تاني."), true);
	}
}

void SahmVipGate::_on_request_completed(int p_result, int p_response_code, const PackedStringArray &p_headers, const PackedByteArray &p_body) {
	request_in_flight = false;
	activate_button->set_disabled(false);

	if (p_result != HTTPRequest::RESULT_SUCCESS) {
		_set_status(String::utf8("مش قادر أوصل للسيرفر. اتأكد من النت وجرّب تاني."), true);
		return;
	}

	// String has no parse_utf8 member in 4.7.2; the static String::utf8
	// builds a String from a UTF-8 buffer with an explicit length.
	const String text = String::utf8((const char *)p_body.ptr(), (int)p_body.size());
	Ref<JSON> json;
	json.instantiate();
	if (json->parse(text) != OK || json->get_data().get_type() != Variant::DICTIONARY) {
		_set_status(String::utf8("حصلت مشكلة في السيرفر. جرّب تاني بعد شوية."), true);
		return;
	}
	const Dictionary data = json->get_data();

	if (bool(data.get("ok", false))) {
		EditorSettings *es = EditorSettings::get_singleton();
		if (es) {
			int64_t expires_at = int64_t(data.get("expires_at", 0));
			if (expires_at <= 0) {
				// Older server without expiry: fall back to 30 days from now
				// so the gate does not ask again on the next launch.
				expires_at = int64_t(Time::get_singleton()->get_unix_time_from_system()) + 30 * 24 * 60 * 60;
			}
			es->set_setting("sahm/vip_activated", true);
			es->set_setting("sahm/vip_token", String(data.get("token", "")));
			es->set_setting("sahm/vip_device", _device_id_hash());
			es->set_setting("sahm/vip_expires_at", expires_at);
			es->save();
		}
		sahm_vip_subscription_ended = false;
		sahm_vip_needs_reentry = false;
		queue_free();
		return;
	}

	const String error = String(data.get("error", ""));
	if (error == "invalid_code") {
		_set_status(String::utf8("الكود ده مش صحيح. راجعه واكتبه زي ما وصلك بالظبط."), true);
	} else if (error == "already_used_other_device") {
		_set_status(String::utf8("الكود ده اتفعّل قبل كده على جهاز تاني، وكل كود يعمل على جهاز واحد فقط."), true);
	} else if (error == "expired") {
		_set_status(String::utf8("اشتراكك خلص، الكود ده كان لمدة شهر وعدّى. اشتري كود جديد من الموقع واكتبه هنا عشان تفتح المحرك."), true);
	} else if (error == "revoked") {
		_set_status(String::utf8("الكود ده اتلغى. لو اشتريت فعلاً، كلّم الدعم."), true);
	} else if (error == "rate_limited") {
		_set_status(String::utf8("محاولات كتير في وقت قصير. استنى دقيقة وجرّب تاني."), true);
	} else {
		_set_status(String::utf8("حصلت مشكلة في السيرفر. جرّب تاني بعد شوية."), true);
	}
}

void SahmVipGate::shortcut_input(const Ref<InputEvent> &p_event) {
	// While the gate is up, editor shortcuts behind it must not work. Text
	// typing still reaches the LineEdit because GUI input runs before
	// shortcut input. Note: the C++ virtual is Node::shortcut_input; the
	// underscored _shortcut_input is only the script (GDVIRTUAL) name.
	accept_event();
}

void SahmVipGate::_notification(int p_what) {
	if (p_what == NOTIFICATION_READY) {
		code_edit->grab_focus();
	}
}

SahmVipGate::SahmVipGate() {
	set_anchors_preset(PRESET_FULL_RECT);
	set_mouse_filter(MOUSE_FILTER_STOP);
	set_layout_direction(LAYOUT_DIRECTION_RTL);
	set_z_index(4096);
	set_process_shortcut_input(true);
	// Controls without a shortcut context are called only after every
	// context control (SceneTree::_call_input_pause), so editor shortcuts
	// could fire first. Using the gate itself as context puts it in the
	// main pass while focus is on the code field inside it.
	set_shortcut_context(this);

	ColorRect *background = memnew(ColorRect);
	background->set_color(Color(0.07, 0.04, 0.14, 1.0)); // Deep Sahm purple.
	background->set_anchors_preset(PRESET_FULL_RECT);
	add_child(background);

	CenterContainer *center = memnew(CenterContainer);
	center->set_anchors_preset(PRESET_FULL_RECT);
	add_child(center);

	PanelContainer *panel = memnew(PanelContainer);
	panel->add_theme_style_override("panel", _make_style(Color(0.11, 0.07, 0.22, 1.0), 18));
	panel->set_custom_minimum_size(Size2(420, 0));
	center->add_child(panel);

	MarginContainer *margin = memnew(MarginContainer);
	margin->add_theme_constant_override("margin_left", 28);
	margin->add_theme_constant_override("margin_right", 28);
	margin->add_theme_constant_override("margin_top", 28);
	margin->add_theme_constant_override("margin_bottom", 28);
	panel->add_child(margin);

	VBoxContainer *vbox = memnew(VBoxContainer);
	vbox->add_theme_constant_override("separation", 16);
	margin->add_child(vbox);

	Label *title = memnew(Label);
	title->set_text(String::utf8("محرك سهم VIP"));
	title->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	title->add_theme_font_size_override("font_size", 34);
	title->add_theme_color_override("font_color", Color(1, 1, 1));
	vbox->add_child(title);

	Label *subtitle = memnew(Label);
	subtitle->set_text(String::utf8("اكتب كود التفعيل اللي وصلك بعد الشراء من الموقع عشان تفتح المحرك."));
	subtitle->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	subtitle->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	subtitle->add_theme_font_size_override("font_size", 18);
	subtitle->add_theme_color_override("font_color", Color(0.85, 0.8, 1.0));
	vbox->add_child(subtitle);

	code_edit = memnew(LineEdit);
	code_edit->set_placeholder("SAHM-XXXX-XXXX-XXXX");
	code_edit->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	code_edit->set_layout_direction(LAYOUT_DIRECTION_LTR); // Codes are Latin letters.
	code_edit->set_max_length(24);
	code_edit->set_custom_minimum_size(Size2(0, 56));
	code_edit->add_theme_font_size_override("font_size", 22);
	code_edit->connect("text_submitted", callable_mp(this, &SahmVipGate::_on_activate_pressed).unbind(1));
	vbox->add_child(code_edit);

	activate_button = memnew(Button);
	activate_button->set_text(String::utf8("تفعيل"));
	activate_button->set_custom_minimum_size(Size2(0, 56));
	activate_button->add_theme_font_size_override("font_size", 22);
	activate_button->add_theme_color_override("font_color", Color(1, 1, 1));
	activate_button->add_theme_color_override("font_hover_color", Color(1, 1, 1));
	activate_button->add_theme_color_override("font_pressed_color", Color(1, 1, 1));
	activate_button->add_theme_style_override("normal", _make_style(Color(0.486, 0.227, 0.929, 1.0), 12)); // Sahm purple #7C3AED.
	activate_button->add_theme_style_override("hover", _make_style(Color(0.545, 0.31, 0.965, 1.0), 12));
	activate_button->add_theme_style_override("pressed", _make_style(Color(0.42, 0.18, 0.82, 1.0), 12));
	activate_button->add_theme_style_override("disabled", _make_style(Color(0.35, 0.3, 0.5, 1.0), 12));
	activate_button->connect("pressed", callable_mp(this, &SahmVipGate::_on_activate_pressed));
	vbox->add_child(activate_button);

	status_label = memnew(Label);
	status_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	status_label->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	status_label->add_theme_font_size_override("font_size", 17);
	vbox->add_child(status_label);
	if (sahm_vip_subscription_ended) {
		_set_status(String::utf8("اشتراكك خلص بعد شهر. اشتري كود جديد من الموقع واكتبه هنا عشان تفتح المحرك."), true);
	} else if (sahm_vip_needs_reentry) {
		_set_status(String::utf8("حدّثنا نظام الاشتراك الشهري. اكتب كودك مرة واحدة تاني عشان يتسجل تاريخ انتهائه."), false);
	}

	Label *hint = memnew(Label);
	hint->set_text(String::utf8("كل كود يعمل على جهاز واحد فقط ولمدة شهر من أول تفعيل. التفعيل بيتحفظ على جهازك ومش هيتطلب منك كل مرة."));
	hint->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	hint->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	hint->add_theme_font_size_override("font_size", 15);
	hint->add_theme_color_override("font_color", Color(0.65, 0.6, 0.85));
	vbox->add_child(hint);

	http = memnew(HTTPRequest);
	http->set_timeout(15.0);
	http->connect("request_completed", callable_mp(this, &SahmVipGate::_on_request_completed));
	add_child(http);
}
