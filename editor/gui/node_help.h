/* Sahm Engine: Arabic help text for common nodes. */

#pragma once

#include "core/object/class_db.h"
#include "core/string/ustring.h"

inline String sahm_get_node_help(const StringName &p_class) {
	struct Entry {
		const char *name;
		const char *description;
		const char *example;
	};
	static const Entry entries[] = {
		{ "Node", "العقدة الأساسية، تُستخدم لتنظيم باقي العقد.", "extends Node\nfunc _ready():\n\tprint(\"Hello\")" },
		{ "Node2D", "أساس كل شيء ثنائي الأبعاد: مكان ودوران وحجم.", "position.x += 10" },
		{ "Node3D", "أساس كل شيء ثلاثي الأبعاد.", "position.y += 1.0" },
		{ "Sprite2D", "تعرض صورة في اللعبة ثنائية الأبعاد.", "texture = load(\"res://icon.svg\")" },
		{ "Camera2D", "الكاميرا: تحدد الجزء الظاهر من اللعبة.", "zoom = Vector2(2, 2)" },
		{ "Camera3D", "كاميرا العالم ثلاثي الأبعاد.", "current = true" },
		{ "MeshInstance3D", "تعرض مجسمًا ثلاثي الأبعاد.", "mesh = BoxMesh.new()" },
		{ "Control", "أساس عناصر الواجهة.", "size = Vector2(200, 100)" },
		{ "Label", "تعرض نصًا على الشاشة.", "text = \"Score: 10\"" },
		{ "Button", "زر يضغط عليه اللاعب.", "pressed.connect(func(): print(\"Click\"))" },
		{ "CharacterBody2D", "شخصية يتحكم فيها الكود، مثل البطل.", "velocity.x = 200\nmove_and_slide()" },
		{ "Area2D", "منطقة تكتشف دخول الأجسام، مثل العملات.", "body_entered.connect(func(b): queue_free())" },
		{ "CollisionShape2D", "شكل التصادم، تُوضع داخل جسم أو منطقة.", "shape = CircleShape2D.new()" },
		{ "RigidBody2D", "جسم يتحرك بالفيزياء، مثل كرة تسقط.", "apply_impulse(Vector2(0, -300))" },
		{ "StaticBody2D", "جسم ثابت، مثل الأرض والحوائط.", "# Add a CollisionShape2D child" },
		{ "Timer", "مؤقت ينفذ شيئًا بعد مدة.", "start(2.0)\nawait timeout" },
		{ "AudioStreamPlayer", "تشغل الأصوات والموسيقى.", "play()" },
		{ "AnimationPlayer", "تشغل الحركات (الأنيميشن).", "play(\"walk\")" },
	};

	StringName current = p_class;
	while (current != StringName()) {
		for (const Entry &entry : entries) {
			if (current == StringName(entry.name)) {
				String text = String(current) + "\n\n" + String::utf8(entry.description) + "\n\n" + String::utf8("مثال:") + "\n" + String::utf8(entry.example);
				return text;
			}
		}
		current = ClassDB::get_parent_class(current);
	}
	return String(p_class) + "\n\n" + String::utf8("لا يوجد شرح لهذه العقدة بعد.");
}
