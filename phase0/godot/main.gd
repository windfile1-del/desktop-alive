extends Node3D

const WorldPack := preload("res://world_pack.gd")
var world := WorldPack.new()
var landmarks: Array[MeshInstance3D] = []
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

# Phase 0 uses the narrow, unquoted ASCII format from make_fixture.py.
# Validate every row (including residents outside the selected tier) before spawning anything.
const BOX_NAMES := ["island_west", "island_east", "bridge", "workshop", "library", "water"]
var decimal := RegEx.create_from_string("^-?[0-9]+(?:\\.[0-9]+)?$")
var natural := RegEx.create_from_string("^(?:0|[1-9][0-9]{0,2})$")
var rgb := RegEx.create_from_string("^[0-9a-fA-F]{6}$")

func rows(path: String, header: String, count: int) -> Array[PackedStringArray]:
	var file := FileAccess.open(path, FileAccess.READ)
	var output: Array[PackedStringArray] = []
	if file == null or file.get_length() > (count + 1) * 257:
		return output
	var bytes := file.get_buffer(file.get_length())
	for byte in bytes:
		if byte != 10 and byte != 13 and (byte < 32 or byte > 126):
			return []
	var lines := bytes.get_string_from_ascii().replace("\r\n", "\n").trim_suffix("\n").split("\n")
	if lines.size() != count + 1 or lines[0] != header:
		return []
	var width := header.count(",") + 1
	for i in range(1, lines.size()):
		var line := lines[i]
		if line.length() > 255 or line.contains("\r"):
			return []
		var fields := line.split(",")
		if fields.size() != width:
			return []
		output.append(fields)
	return output

func coordinate(value: String) -> bool:
	if decimal.search(value) == null:
		return false
	var number := float(value)
	return is_finite(number) and absf(number) <= 10000.0 and (number == 0 or absf(number) >= 0.000001)

func load_fixture() -> bool:
	var scene := rows("res://scene.csv", "name,x,y,z,sx,sy,sz,color", 6)
	var legs := rows("res://route.csv", "x,z,leg_ticks", 4)
	var roster := rows("res://residents.csv", "id,phase,home_x,home_z", 50)
	if scene.is_empty() or legs.is_empty() or roster.is_empty():
		return false
	for i in scene.size():
		var r := scene[i]
		if r[0] != BOX_NAMES[i] or rgb.search(r[7]) == null:
			return false
		for j in range(1, 7):
			if not coordinate(r[j]) or (j >= 4 and float(r[j]) <= 0):
				return false
	for r in legs:
		if not coordinate(r[0]) or not coordinate(r[1]) or natural.search(r[2]) == null:
			return false
		var duration := int(r[2])
		if duration < 1 or duration > 120:
			return false
		route.append(Vector2(float(r[0]), float(r[1])))
		leg_ticks.append(duration)
		cycle_ticks += duration
	if cycle_ticks != 120:
		return false
	for i in roster.size():
		var r := roster[i]
		if r[0] != str(i + 1) or natural.search(r[1]) == null or int(r[1]) >= cycle_ticks:
			return false
		if not coordinate(r[2]) or not coordinate(r[3]):
			return false
		phases.append(int(r[1]))
		homes.append(Vector3(float(r[2]), .55, float(r[3])))
	for r in scene:
		var paint := Color("#" + r[7])
		if not world.palette.is_empty():
			match r[0]:
				"island_west": paint = world.palette[WorldPack.WEST]
				"island_east": paint = world.palette[WorldPack.EAST]
				"water": paint = world.palette[WorldPack.WATER]
		box(r[0], Vector3(float(r[1]),float(r[2]),float(r[3])),
			Vector3(float(r[4]),float(r[5]),float(r[6])), paint)
	return true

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
	var tier_set := false
	var self_test := false
	var world_set := false
	var world_id := ""
	for arg in args:
		if arg == "--self-test" and not self_test:
			self_test = true
		elif not world_set and arg.begins_with("--world="):
			world_set = true
			world_id = arg.trim_prefix("--world=")
		elif not tier_set and arg in ["--residents=3", "--residents=30", "--residents=50"]:
			count = int(arg.trim_prefix("--residents="))
			tier_set = true
		else:
			printerr("Invalid argument: ", arg)
			get_tree().quit(2)
			return
	if world_set and not world.read_data(world_id):
		printerr("Invalid world pack")
		get_tree().quit(2)
		return
	if not load_fixture():
		printerr("Invalid fixture: scene.csv, route.csv or residents.csv")
		get_tree().quit(2)
		return
	if world_set:
		get_window().title = "Desktop Alive / " + world.title
		RenderingServer.set_default_clear_color(world.palette[WorldPack.SKY])
		for part in world.pieces:
			landmarks.append(box("world_" + str(landmarks.size()), part.center, part.size, part.away))
		print("WORLD_PACK version=1 id=", world_id, " boxes=", landmarks.size(), " signals=", world.signals)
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
		var c := RESIDENT_COLOR if i >= 3 else [Color("#ffe19a"), Color("#fbbbd9"), Color("#81e2d2")][i] as Color
		people.append(box("resident_" + str(i + 1), Vector3.ZERO, Vector3(.28,.6,.28), c))
	position_people(0)
	if self_test:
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
		set_recalled(not recalled)
	elif event.keycode == KEY_P:
		set_stopped(not stopped)

func set_recalled(value: bool) -> void:
	recalled = value
	position_people(int(clock_seconds * 10.0))
	for i in landmarks.size():
		var material := landmarks[i].material_override as StandardMaterial3D
		var part := world.pieces[i]
		material.albedo_color = part.home if recalled else part.away

func landmarks_match(value: bool) -> bool:
	if landmarks.size() != world.pieces.size():
		return false
	for i in landmarks.size():
		var material := landmarks[i].material_override as StandardMaterial3D
		var part := world.pieces[i]
		if not landmarks[i].position.is_equal_approx(part.center):
			return false
		if not (landmarks[i].mesh as BoxMesh).size.is_equal_approx(part.size):
			return false
		if not material.albedo_color.is_equal_approx(part.home if value else part.away):
			return false
	return true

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
	good = good and landmarks_match(false)
	set_recalled(true)
	good = good and landmarks_match(true)
	position_people(29)
	for i in people.size():
		good = good and people[i].position.is_equal_approx(homes[i])
	set_recalled(false)
	good = good and landmarks_match(false)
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
