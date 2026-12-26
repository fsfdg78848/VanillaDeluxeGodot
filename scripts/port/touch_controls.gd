extends Control
class_name PortTouchControls
## Android touch overlay. It feeds the same InputMap actions as a keyboard/gamepad.
## Coordinates use the game's 384x216 logical play area, not physical screen pixels.

signal pause_tapped
signal item_tapped

const GAME_W := 384.0
const GAME_H := 216.0

var _finger_actions: Dictionary = {} # touch index -> InputMap action
var _action_fingers: Dictionary = {} # action -> {touch index: true}
var _opacity := 0.55
var _size_scale := 1.0


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	process_mode = Node.PROCESS_MODE_ALWAYS
	_read_settings()
	refresh_layout()


## Called after the game switches between widescreen and the two-screen DS layout.
func refresh_layout() -> void:
	if not is_inside_tree():
		return
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	queue_redraw()


func _read_settings() -> void:
	var pg := get_node_or_null("/root/PortGame")
	if pg == null:
		return
	var opacity_text: String = str(pg.value("touch_opacity")).trim_suffix("%")
	if opacity_text.is_valid_float():
		_opacity = clampf(float(opacity_text) / 100.0, 0.3, 0.9)
	match pg.value("touch_size"):
		"Large": _size_scale = 1.18
		"Small": _size_scale = 0.86
		_: _size_scale = 1.0


func _notification(what: int) -> void:
	if what == NOTIFICATION_APPLICATION_FOCUS_OUT:
		_release_all()
	elif what == NOTIFICATION_RESIZED:
		queue_redraw()


func _layout() -> Dictionary:
	var view := get_viewport_rect().size
	var w := minf(view.x, GAME_W)
	var h := minf(view.y, GAME_H)
	var s := _size_scale
	return {
		"width": w,
		"height": h,
		"scale": s,
		"up": Vector2(52.0, h - 78.0) * Vector2(1.0, 1.0),
		"down": Vector2(52.0, h - 26.0),
		"left": Vector2(26.0, h - 52.0),
		"right": Vector2(78.0, h - 52.0),
		"jump": Vector2(w - 80.0, h - 50.0),
		"run": Vector2(w - 29.0, h - 34.0),
		"item": Vector2(w - 29.0, h - 86.0),
		"pause": Vector2(w - 19.0, 19.0),
	}


func _input(event: InputEvent) -> void:
	if event is InputEventScreenTouch:
		var touch := event as InputEventScreenTouch
		if touch.pressed:
			var hit := _hit_test(touch.position)
			if hit == "__pause":
				_release_all()
				pause_tapped.emit()
			elif hit == "__item":
				item_tapped.emit()
			else:
				_set_finger_action(touch.index, hit)
		else:
			_release_finger(touch.index)
	elif event is InputEventScreenDrag:
		var drag := event as InputEventScreenDrag
		var hit := _hit_test(drag.position)
		if hit == "__pause" or hit == "__item":
			hit = ""
		_set_finger_action(drag.index, hit)


func _hit_test(pos: Vector2) -> String:
	var l := _layout()
	if l.width < 280.0 or l.height < 170.0:
		return ""
	var s: float = l.scale
	var choices := [
		{"action": "move_up", "center": l.up, "radius": 23.0 * s},
		{"action": "move_down", "center": l.down, "radius": 23.0 * s},
		{"action": "move_left", "center": l.left, "radius": 23.0 * s},
		{"action": "move_right", "center": l.right, "radius": 23.0 * s},
		{"action": "jump", "center": l.jump, "radius": 25.0 * s},
		{"action": "run", "center": l.run, "radius": 22.0 * s},
		{"action": "__item", "center": l.item, "radius": 21.0 * s},
		{"action": "__pause", "center": l.pause, "radius": 17.0 * s},
	]
	var winner := ""
	var best := INF
	for b in choices:
		var d: float = pos.distance_to(b.center)
		if d <= b.radius and d < best:
			best = d
			winner = b.action
	return winner


func _set_finger_action(finger: int, action: String) -> void:
	var old: String = _finger_actions.get(finger, "")
	if old == action:
		return
	if old != "":
		_release_finger(finger)
	if action == "":
		return
	_finger_actions[finger] = action
	var ids: Dictionary = _action_fingers.get(action, {})
	var was_empty := ids.is_empty()
	ids[finger] = true
	_action_fingers[action] = ids
	if was_empty:
		Input.action_press(action)


func _release_finger(finger: int) -> void:
	var action: String = _finger_actions.get(finger, "")
	if action == "":
		return
	_finger_actions.erase(finger)
	var ids: Dictionary = _action_fingers.get(action, {})
	ids.erase(finger)
	if ids.is_empty():
		_action_fingers.erase(action)
		Input.action_release(action)
	else:
		_action_fingers[action] = ids


func _release_all() -> void:
	for action in _action_fingers.keys():
		Input.action_release(str(action))
	_action_fingers.clear()
	_finger_actions.clear()


func _draw() -> void:
	var l := _layout()
	if l.width < 280.0 or l.height < 170.0:
		return
	var s: float = l.scale
	_draw_arrow(l.up, Vector2.UP, "move_up", s)
	_draw_arrow(l.down, Vector2.DOWN, "move_down", s)
	_draw_arrow(l.left, Vector2.LEFT, "move_left", s)
	_draw_arrow(l.right, Vector2.RIGHT, "move_right", s)
	_draw_button(l.jump, 20.0 * s, "A", "jump", s)
	_draw_button(l.run, 17.0 * s, "B", "run", s)
	_draw_button(l.item, 16.0 * s, "I", "__item", s)
	_draw_button(l.pause, 12.0 * s, "Ⅱ", "__pause", s)


func _draw_button(center: Vector2, radius: float, label: String, action: String, s: float) -> void:
	var active := _action_fingers.has(action)
	var fill_alpha := minf(0.88, _opacity * 0.62 + (0.22 if active else 0.0))
	draw_circle(center, radius, Color(0.025, 0.04, 0.08, fill_alpha))
	draw_arc(center, radius, 0.0, TAU, 40, Color(1.0, 1.0, 1.0, minf(1.0, _opacity + 0.22)), maxf(1.2, 1.5 * s), true)
	var font_size := maxi(9, roundi(11.0 * s))
	draw_string(ThemeDB.fallback_font, center + Vector2(0.0, font_size * 0.34), label,
		HORIZONTAL_ALIGNMENT_CENTER, -1.0, font_size, Color(1.0, 1.0, 1.0, minf(1.0, _opacity + 0.35)))


func _draw_arrow(center: Vector2, direction: Vector2, action: String, s: float) -> void:
	_draw_button(center, 17.0 * s, "", action, s)
	var d := direction.normalized()
	var side := Vector2(-d.y, d.x)
	var tip := center + d * 8.0 * s
	var base := center - d * 5.0 * s
	var points := PackedVector2Array([tip, base + side * 6.5 * s, base - side * 6.5 * s])
	draw_colored_polygon(points, Color(1.0, 1.0, 1.0, minf(1.0, _opacity + 0.35)))
