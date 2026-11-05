extends CenterContainer

const MATCH := "res://UnitreeG1Multiplayer.tscn"
const MENU := "res://OmniSyncMultiplayer/demo/scenes/menu.tscn"

@onready var status: Label = $Options/Status
@onready var modes: OptionButton = $Options/RelayMode
@onready var play: Button = $Options/Play


func _ready() -> void:
	modes.add_item("Force EOS relay", EOS.P2P.RelayControl.ForceRelays)
	modes.add_item("Direct only", EOS.P2P.RelayControl.NoRelays)
	modes.add_item("Allow relay fallback", EOS.P2P.RelayControl.AllowRelays)
	play.pressed.connect(connect_match)
	$Options/Back.pressed.connect(func() -> void: get_tree().change_scene_to_file(MENU))
	OmniManager.eos_logged_in.connect(on_login)
	OmniManager.eos_error.connect(on_error)
	OmniManager.matchmaking_status_changed.connect(on_status)
	OmniManager.match_started.connect(on_match_started)
	play.disabled = not OmniManager.is_logged_in
	status.text = "Ready" if OmniManager.is_logged_in else "Waiting for EOS login"
	if get_tree().has_meta("g1_lobby_notice"):
		status.text = get_tree().get_meta("g1_lobby_notice")
		get_tree().remove_meta("g1_lobby_notice")


func connect_match() -> void:
	if FileAccess.get_file_as_bytes("res://models/g1_walk/policy.bin").size() != 125616:
		status.text = "This build is missing the G1 walking policy. Re-export with the G1 asset filters."
		return
	var mode := modes.get_selected_id() as EOS.P2P.RelayControl
	var result := HP2P.set_relay_control(mode)
	if result != EOS.Result.Success or HP2P.get_relay_control() != mode:
		status.text = "EOS rejected the selected relay mode."
		return
	play.disabled = true
	$Options/Back.disabled = true
	print("G1 EOS relay setting applied: ", mode)
	OmniManager.search_for_match(OmniManager.G1_BUCKET_PREFIX + "DUAL-" + str(mode), 2)


func on_login(_puid: String) -> void:
	play.disabled = false
	status.text = "Ready"


func on_error(context: String, message: String) -> void:
	status.text = context + " — " + message
	play.disabled = not OmniManager.is_logged_in
	$Options/Back.disabled = false


func on_status(message: String) -> void:
	status.text = message
	if not OmniManager.is_searching and OmniManager.current_lobby == null:
		play.disabled = not OmniManager.is_logged_in
		$Options/Back.disabled = false


func on_match_started() -> void:
	get_tree().change_scene_to_file(MATCH)
