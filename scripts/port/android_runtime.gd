extends Node
## Android device bridge. This autoload forwards Godot actions and DS bottom-screen
## stylus input into NsmbAndroidBridge. It is deliberately inactive on desktop.
##
## The native core does not yet consume these frames; Phase 11 verifies and exposes
## the same device boundary that services_frame(pad, x, y) will use later.

const WORLD := preload("res://scripts/port/world_1_1.gd")

const DS_BUTTONS := [
	{"action": "jump", "mask": 1 << 0},          # DS A
	{"action": "run", "mask": 1 << 1},           # DS B
	{"action": "use_item", "mask": 1 << 2},      # DS Select
	{"action": "pause", "mask": 1 << 3},         # DS Start
	{"action": "move_right", "mask": 1 << 4},
	{"action": "move_left", "mask": 1 << 5},
	{"action": "move_up", "mask": 1 << 6},
	{"action": "move_down", "mask": 1 << 7},
	{"action": "powerup_action", "mask": 1 << 10}, # DS X
	{"action": "tail_attack", "mask": 1 << 11},    # DS Y
]

var _bridge: Object
var _stylus_finger := -1
var _last_input_frame: Dictionary = {}
var _bridge_error := ""


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	if not OS.has_feature("android"):
		return
	if not ClassDB.class_exists(&"NsmbAndroidBridge"):
		_bridge_error = "NsmbAndroidBridge GDExtension class is not registered."
		push_warning(_bridge_error)
		return
	_bridge = ClassDB.instantiate(&"NsmbAndroidBridge")
	if _bridge == null:
		_bridge_error = "NsmbAndroidBridge could not be instantiated."
		push_warning(_bridge_error)
		return
	_bridge.call("set_resumed", true)
	_sync_input()


func _process(_delta: float) -> void:
	if _bridge == null:
		return
	_sync_input()
	_last_input_frame = _bridge.call("sample_input")


func _sync_input() -> void:
	if _bridge == null:
		return
	var mask := 0
	for binding in DS_BUTTONS:
		var action: String = binding["action"]
		if InputMap.has_action(action) and Input.is_action_pressed(action):
			mask |= int(binding["mask"])
	_bridge.call("set_button_mask", mask)


func _notification(what: int) -> void:
	if _bridge == null:
		return
	if what == NOTIFICATION_APPLICATION_FOCUS_OUT:
		_stylus_finger = -1
		_bridge.call("set_resumed", false)
		_last_input_frame = {"pad_bits": 0, "touch_x": -1, "touch_y": -1}
	elif what == NOTIFICATION_APPLICATION_FOCUS_IN:
		_bridge.call("set_resumed", true)
		_sync_input()


func _input(event: InputEvent) -> void:
	if _bridge == null:
		return
	if event is InputEventScreenTouch:
		var touch := event as InputEventScreenTouch
		if touch.pressed:
			if _stylus_finger != -1:
				return
			var point := _map_to_ds_bottom(touch.position)
			if point.x >= 0:
				_stylus_finger = touch.index
				_bridge.call("set_touch", point.x, point.y, true)
		elif touch.index == _stylus_finger:
			_stylus_finger = -1
			_bridge.call("clear_touch")
	elif event is InputEventScreenDrag:
		var drag := event as InputEventScreenDrag
		if drag.index == _stylus_finger:
			var point := _map_to_ds_bottom(drag.position)
			if point.x >= 0:
				_bridge.call("set_touch", point.x, point.y, true)
			else:
				_bridge.call("clear_touch")


func _map_to_ds_bottom(position: Vector2) -> Vector2i:
	if not WORLD.show_bottom:
		return Vector2i(-1, -1)
	var origin := Vector2(64.0, 216.0)
	if WORLD.side_panel:
		origin = Vector2(384.0, 12.0)
	var point := position - origin
	if point.x < 0.0 or point.y < 0.0 or point.x >= 256.0 or point.y >= 192.0:
		return Vector2i(-1, -1)
	return Vector2i(floori(point.x), floori(point.y))


## Hook for the eventual game-core pump; returns the most recently sampled DS frame.
func input_frame() -> Dictionary:
	return _last_input_frame


## PCM16LE producer and stereo-float consumer endpoints for the Android audio backend.
## No audio is fabricated: until the original core provides samples the queue stays empty.
func push_pcm16le(samples: PackedByteArray) -> bool:
	if _bridge == null:
		return false
	return bool(_bridge.call("push_pcm16le", samples))


func pop_pcm_stereo(max_frames: int) -> PackedVector2Array:
	if _bridge == null or max_frames <= 0:
		return PackedVector2Array()
	return _bridge.call("pop_pcm_stereo", mini(max_frames, 4096))


func bridge_diagnostics() -> Dictionary:
	if _bridge == null:
		return {"bridge_ready": false, "reason": _bridge_error}
	return _bridge.call("diagnostics")
