extends RefCounted

# DAWP/1: only read baked primitives. Neither the package nor its ID may
# nominate a scene, asset path, OS action or script.
enum { SKY, HORIZON, WATER, WEST, EAST }
const LIMIT := 96

class Piece:
	var center: Vector3
	var size: Vector3
	var away: Color
	var home: Color

var title := ""
var palette: Array[Color] = []
var pieces: Array[Piece] = []
var signals := 0
var ink := RegEx.create_from_string("^[0-9A-F]{6}\\z")
var integer := RegEx.create_from_string("^(?:0|-?[1-9][0-9]{0,3})\\z")

func add_piece(row: PackedStringArray) -> bool:
	if row.size() != 8 or ink.search(row[6]) == null or ink.search(row[7]) == null:
		return false
	var cm: Array[int] = []
	for i in 6:
		if integer.search(row[i]) == null:
			return false
		cm.append(int(row[i]))
		if i >= 3 and (cm[i] < 1 or cm[i] > 300):
			return false
	# Compare doubled centimetres so the entire box, not just its centre,
	# stays within the water bands outside the patrol routes and homes.
	var x := 2 * absi(cm[0])
	var y := 2 * cm[1]
	var z := 2 * absi(cm[2])
	var side := x - cm[3] >= 1760
	var channel := z - cm[5] >= 930 and (cm[2] > 0 or x - cm[3] >= 200)
	if not (side or channel) or x + cm[3] > 2240 or z + cm[5] > 1360:
		return false
	if y - cm[4] < -350 or y + cm[4] > (510 if side or cm[2] < 0 else 110):
		return false
	var piece := Piece.new()
	piece.center = Vector3(cm[0], cm[1], cm[2]) / 100.0
	piece.size = Vector3(cm[3], cm[4], cm[5]) / 100.0
	piece.away = Color("#" + row[6])
	piece.home = Color("#" + row[7])
	if row[6] != row[7]:
		signals += 1
	pieces.append(piece)
	return true

func read_data(id: String) -> bool:
	if RegEx.create_from_string("^[a-z][a-z0-9-]{0,23}\\z").search(id) == null:
		return false
	var file := FileAccess.open("res://worlds/wp_" + id + ".daw", FileAccess.READ)
	if file == null or file.get_length() > 8192 or file.get_length() < 1:
		return false
	var bytes := file.get_buffer(file.get_length())
	for byte in bytes:
		if byte != 10 and byte != 13 and (byte < 32 or byte > 126):
			return false
	var raw := bytes.get_string_from_ascii().replace("\r\n", "\n")
	var lines := raw.trim_suffix("\n").split("\n")
	if raw.contains("\r") or lines.size() < 3 or lines.size() > LIMIT + 2:
		return false
	var head := lines[0].split(",")
	if head.size() != 5 or head[0] != "DAWP" or head[1] != "1" or head[2] != id:
		return false
	if head[4] != str(lines.size() - 2) or RegEx.create_from_string("^[A-Za-z][A-Za-z0-9 ]{0,17}\\z").search(head[3]) == null:
		return false
	title = head[3]
	var paint := lines[1].split(",")
	if paint.size() != 6 or paint[0] != "paint":
		return false
	for i in range(1, 6):
		if ink.search(paint[i]) == null:
			return false
		palette.append(Color("#" + paint[i]))
	for i in range(2, lines.size()):
		if not add_piece(lines[i].split(",")):
			return false
	return signals > 0
