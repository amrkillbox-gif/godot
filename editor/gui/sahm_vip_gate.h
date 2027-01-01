/**************************************************************************/
/*  sahm_vip_gate.h                                                       */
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

#pragma once

#include "scene/gui/control.h"

class Button;
class HTTPRequest;
class Label;
class LineEdit;

// Sahm VIP: full-screen activation gate shown before the Project Manager or
// the editor can be used. This file only exists on the sahm-vip branch; the
// free build (sahm472) never asks for a code.
class SahmVipGate : public Control {
	GDCLASS(SahmVipGate, Control);

	LineEdit *code_edit = nullptr;
	Button *activate_button = nullptr;
	Label *status_label = nullptr;
	HTTPRequest *http = nullptr;
	bool request_in_flight = false;

	static String _device_id_hash();
	static String _normalize_code(const String &p_code);
	void _set_status(const String &p_text, bool p_is_error);
	void _update_activate_button_color();
	void _on_code_text_changed(const String &p_new_text);
	void _on_activate_pressed();
	void _on_request_completed(int p_result, int p_response_code, const PackedStringArray &p_headers, const PackedByteArray &p_body);

protected:
	void _notification(int p_what);
	virtual void shortcut_input(const Ref<InputEvent> &p_event) override;

public:
	// True when this device already activated successfully in a past launch.
	static bool is_activated();

	// Adds the gate on top of p_parent unless already activated (or a gate is
	// already showing). Safe to call from both ProjectManager and EditorNode.
	static void show_if_needed(Node *p_parent);

	SahmVipGate();
};
