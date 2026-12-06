extends Node3D

const RESIDENT_COLOR := Color("#faf0be")
var route: Array[Vector2] = []
var leg_ticks: Array[int] = []
var cycle_ticks := 0
var previous_tick := -1
var people: Array[Node3D] = []
var phases: Array[int] = []
var homes: Array[Vector3] = []
var clock_seconds := 0.0
var recalled := false
var stopped := false

func rows(path: String) -> Array[PackedStringArray]:
	var file := FileAccess.open(path, FileAccess.READ)
	var output: Array[PackedStringArray] = []
	if file == null:
		return output
	file.get_csv_line()
	while not file.eof_reached():
		var row := file.get_csv_line()
		if row.size() > 1:
			output.append(row)
	return output

func box(box_name: String, position_world: Vector3, size: Vector3, color: Color) -> MeshInstance3D:
	var geometry := BoxMesh.new()
	geometry.size = size
	var material := StandardMaterial3D.new()
	material.albedo_color = color
	var shape := MeshInstance3D.new()
	shape.name = box_name
	shape.mesh = geometry
	shape.material_override = material
	add_child(shape)
	shape.position = position_world
	return shape

func sample_route(tick: int, phase: int) -> Vector3:
	var t := posmod(tick + phase, cycle_ticks)
	for i in range(route.size()):
		if t < leg_ticks[i]:
			var p: Vector2 = route[i].lerp(route[(i + 1) % route.size()], float(t) / leg_ticks[i])
			return Vector3(p.x, .55, p.y)
		t -= leg_ticks[i]
	return Vector3.ZERO

func position_people(tick: int) -> void:
	for i in people.size():
		people[i].position = homes[i] if recalled else sample_route(tick, phases[i])

func _ready() -> void:
	var args := OS.get_cmdline_user_args()
	var count := 3
	for n in [30, 50]:
		if "--residents=" + str(n) in args:
			count = n
	var scene := rows("res://scene.csv")
	for r in scene:
		box(r[0], Vector3(float(r[1]),float(r[2]),float(r[3])),
			Vector3(float(r[4]),float(r[5]),float(r[6])), Color("#" + r[7]))
	for r in rows("res://route.csv"):
		route.append(Vector2(float(r[0]), float(r[1])))
		var duration := int(r[2])
		leg_ticks.append(duration)
		cycle_ticks += duration
	var roster := rows("res://residents.csv")
	if roster.size() != 50 or scene.size() != 6 or route.size() != 4 or cycle_ticks != 120:
		printerr("Missing fixture rows")
		get_tree().quit(2)
		return
	var camera := Camera3D.new()
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	camera.size = 22.0
	add_child(camera)
	camera.position = Vector3(11, 14, 14)
	camera.look_at(Vector3.ZERO)
	camera.make_current()
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-62., -28., 0.)
	sun.light_energy = 1.1
	add_child(sun)
	for i in range(count):
		var r := roster[i]
		var c := RESIDENT_COLOR if i >= 3 else [Color("#ffe19a"), Color("#fbbbd9"), Color("#81e2d2")][i] as Color
		people.append(box("resident_" + r[0], Vector3.ZERO, Vector3(.28,.6,.28), c))
		phases.append(int(r[1]))
		homes.append(Vector3(float(r[2]), .55, float(r[3])))
	position_people(0)
	if "--self-test" in args:
		run_checks(count)

func _process(delta: float) -> void:
	if not stopped:
		clock_seconds += delta
		var tick := int(clock_seconds * 10.0)
		if tick != previous_tick:
			previous_tick = tick
			position_people(tick)

func _unhandled_key_input(event: InputEvent) -> void:
	if not event.is_pressed() or event.is_echo():
		return
	if event.keycode == KEY_R:
		recalled = not recalled
		position_people(int(clock_seconds * 10.0))
	elif event.keycode == KEY_P:
		set_stopped(not stopped)

func set_stopped(value: bool) -> void:
	stopped = value
	RenderingServer.render_loop_enabled = not stopped

func run_checks(count: int) -> void:
	var good := people.size() == count
	good = good and sample_route(0,0).is_equal_approx(Vector3(-5.,.55,-.72))
	good = good and sample_route(26,0).is_equal_approx(Vector3(0.,.55,-.72))
	good = good and sample_route(60,0).is_equal_approx(Vector3(5.,.55,.72))
	good = good and sample_route(0,37).is_equal_approx(sample_route(157,0))
	for p in phases:
		good = good and sample_route(0,p).is_equal_approx(sample_route(120,p))
	recalled = true
	position_people(29)
	for i in people.size():
		good = good and people[i].position.is_equal_approx(homes[i])
	set_stopped(true)
	var t := clock_seconds
	_process(1.0)
	good = good and not RenderingServer.render_loop_enabled and clock_seconds == t
	set_stopped(false)
	_process(.1)
	good = good and RenderingServer.render_loop_enabled and clock_seconds > t
	print("PHASE0_HEADLESS ", "PASS" if good else "FAIL", " residents=", count,
		" tests=fixture,route,recall,pause,resume")
	get_tree().quit(0 if good else 1)
