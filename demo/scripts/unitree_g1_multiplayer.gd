extends "res://scripts/unitree_g1_walk.gd"

const LOBBY := "res://G1MultiplayerLobby.tscn"
const WalkScene = preload("res://UnitreeG1Walk.tscn")
const POSE_INTERVAL := 0.05
const CHECKPOINT_INTERVAL := 0.25
const INPUT_TIMEOUT_MS := 300
const CHECKPOINT_CHUNK_BYTES := 800
const MAX_CHECKPOINT_CHUNKS := 8

var epoch := 1
var sequence := 0
var last_checkpoint_sequence := -1
var last_input_sequence := -1
var input_sequence := 0
var remote_input := Vector3.ZERO
var input_received_ms := 0
var pose_elapsed := 0.0
var checkpoint_elapsed := 0.0
var checkpoint: Dictionary
var checkpoint_buffer := PackedByteArray()
var checkpoint_serial := -1
var checkpoint_next_chunk := 0
var checkpoint_chunks := 0
var blend_from := [[], []]
var blend_to := [[], []]
var blend_elapsed := [0.0, 0.0]
var blend_duration := [POSE_INTERVAL, POSE_INTERVAL]
var last_pose_time := [-1.0, -1.0]
var pose_sequences := [-1, -1]
var second: Node3D
var active_host := false
var local_slot := 0
var returning := false
var disconnected_for := 0.0
var ready_peer := 0
var host_unavailable := false
var last_pose_received_ms := 0


func _ready() -> void:
	super._ready()
	if world == null or not world.is_ready():
		call_deferred("return_to_lobby", "G1 assets failed to load. Check the export includes policy.bin, XML and STL files.")
		return
	spawn_second()
	if "--g1-dual-smoke" in OS.get_cmdline_user_args():
		dual_smoke()
		return
	if not connected():
		call_deferred("return_to_lobby", "EOS connection closed before the G1 match loaded.")
		return
	active_host = multiplayer.is_server()
	if not active_host:
		local_slot = 1
		epoch = 0
	OmniManager.host_migrated.connect(on_host_migrated)
	OmniManager.host_unavailable.connect(func() -> void: host_unavailable = not active_host)
	OmniManager.match_ended.connect(on_match_ended)
	multiplayer.peer_disconnected.connect(on_peer_disconnected)
	status.text = "G1 multiplayer | waiting for host poses"


func connected() -> bool:
	return multiplayer.has_multiplayer_peer() and (
		multiplayer.multiplayer_peer.get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTED)


func _physics_process(delta: float) -> void:
	if returning:
		return
	if not connected() or OmniManager.is_migrating_host or host_unavailable:
		disconnected_for += delta
		status.text = "G1 multiplayer | waiting for host migration"
		if disconnected_for > 60.0:
			return_to_lobby("Host migration timed out.")
		return
	disconnected_for = 0.0
	if active_host and multiplayer.is_server():
		var local := keyboard_intent()
		var remote := remote_input if Time.get_ticks_msec() - input_received_ms <= INPUT_TIMEOUT_MS else Vector3.ZERO
		external_drive = true
		external_intent = local if local_slot == 0 else remote
		second.external_intent = local if local_slot == 1 else remote
		super._physics_process(delta)
		second._physics_process(delta)
		status.text = " G1 multiplayer | host | epoch %d | %.2f s | %d contacts\n WASD: drive %s G1   P: patrol   Esc: leave " % [
			epoch, world.get_time(), world.get_ncon(), robot_color()]
		pose_elapsed += delta
		checkpoint_elapsed += delta
		if ready_peer == 0:
			return
		if pose_elapsed >= POSE_INTERVAL:
			pose_elapsed = 0.0
			sequence += 1
			send_pose(0, self)
			send_pose(1, second)
		if checkpoint_elapsed >= CHECKPOINT_INTERVAL:
			checkpoint_elapsed = 0.0
			sequence += 1
			send_checkpoint()
	elif not multiplayer.is_server():
		if last_pose_received_ms == 0:
			status.text = "G1 multiplayer | syncing with host · WASD drives your G1"
		elif Time.get_ticks_msec() - last_pose_received_ms > 3000:
			status.text = "G1 multiplayer | waiting for robot updates · WASD drives your G1"
		pose_elapsed += delta
		if pose_elapsed >= POSE_INTERVAL:
			pose_elapsed = 0.0
			input_sequence += 1
			if epoch == 0:
				if input_sequence % 5 == 1:
					request_epoch.rpc_id(1)
			else:
				receive_input.rpc_id(1, epoch, input_sequence, keyboard_intent())


func spawn_second() -> void:
	second = WalkScene.instantiate()
	second.name = "SecondG1"
	second.position = Vector3(0, 0, 3.5)
	second.external_drive = true
	add_child(second)
	second.set_physics_process(false)
	second.set_process_unhandled_key_input(false)
	second.get_node("Camera3D").clear_current(false)
	$Camera3D.make_current()
	for path in ["UI", "Floor", "Waypoint", "KeyLight"]:
		var decoration := second.get_node_or_null(path)
		if decoration != null:
			decoration.hide()
	var environment := second.get_node_or_null("Environment")
	if environment != null:
		environment.queue_free()
	for child in second.get_node("Robot").find_children("*", "MeshInstance3D"):
		var material: StandardMaterial3D = child.material_override.duplicate()
		material.albedo_color = material.albedo_color.lerp(Color("#e6a453"), 0.65)
		child.material_override = material


func send_pose(slot: int, robot: Node3D) -> void:
	var poses: Array[Transform3D] = []
	for id in robot.links:
		poses.append(robot.links[id].global_transform)
	receive_pose.rpc_id(ready_peer, epoch, sequence, slot, robot.world.get_time(), poses, robot.world.get_ncon())


func _process(delta: float) -> void:
	if returning or second == null:
		return
	if not active_host:
		for slot in range(2):
			if blend_to[slot].is_empty():
				continue
			blend_elapsed[slot] += delta
			var weight := clampf(blend_elapsed[slot] / blend_duration[slot], 0.0, 1.0)
			var robot: Node3D = self if slot == 0 else second
			var index := 0
			for id in robot.links:
				robot.links[id].global_transform = blend_from[slot][index].interpolate_with(blend_to[slot][index], weight)
				index += 1
	var a: Node3D = links[world.body_id("pelvis")]
	var b: Node3D = second.links[second.world.body_id("pelvis")]
	var center := (a.global_position + b.global_position) * 0.5
	var zoom := maxf(1.0, a.global_position.distance_to(b.global_position) / 3.0)
	$Camera3D.look_at_from_position(center + Vector3(3.5, 3.0, 3.3) * zoom, center)


func _unhandled_key_input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo and event.physical_keycode == KEY_ESCAPE:
		return_to_lobby("Left G1 match.")
	elif active_host and connected() and not OmniManager.is_migrating_host:
		# Keep simulation time monotonic for network interpolation.
		if not (event is InputEventKey and event.physical_keycode == KEY_R):
			super._unhandled_key_input(event)


@rpc("any_peer", "call_remote", "reliable")
func request_epoch() -> void:
	var sender := multiplayer.get_remote_sender_id()
	if active_host and multiplayer.is_server() and multiplayer.get_peers().has(sender):
		sync_epoch.rpc_id(sender, epoch, 1 - local_slot)


@rpc("authority", "call_remote", "reliable")
func sync_epoch(host_epoch: int, assigned_slot: int) -> void:
	if not active_host and epoch == 0 and host_epoch > 0 and assigned_slot in [0, 1]:
		local_slot = assigned_slot
		epoch = host_epoch


@rpc("any_peer", "call_remote", "unreliable")
func receive_input(packet_epoch: int, serial: int, intent: Vector3) -> void:
	var sender := multiplayer.get_remote_sender_id()
	var now := Time.get_ticks_msec()
	if not active_host or not multiplayer.is_server() or not multiplayer.get_peers().has(sender):
		return
	if packet_epoch != epoch or serial <= last_input_sequence or now - input_received_ms < 15:
		return
	if not intent.is_finite() or absf(intent.x) > 0.5 or intent.y != 0.0 or absf(intent.z) > 0.71:
		return
	ready_peer = sender
	last_input_sequence = serial
	remote_input = intent
	input_received_ms = now


@rpc("authority", "call_remote", "unreliable")
func receive_pose(packet_epoch: int, serial: int, slot: int, time: float,
		poses: Array[Transform3D], contacts: int) -> void:
	if active_host or packet_epoch != epoch or slot < 0 or slot >= 2:
		return
	var robot: Node3D = self if slot == 0 else second
	if serial <= pose_sequences[slot] or poses.size() != robot.links.size():
		return
	if not is_finite(time) or time < last_pose_time[slot]:
		return
	for pose in poses:
		if not pose.is_finite():
			return
	blend_from[slot].clear()
	for id in robot.links:
		blend_from[slot].append(robot.links[id].global_transform)
	blend_to[slot] = poses
	blend_duration[slot] = clampf(time - last_pose_time[slot], 0.02, 0.15)
	blend_elapsed[slot] = 0.0
	last_pose_time[slot] = time
	pose_sequences[slot] = serial
	last_pose_received_ms = Time.get_ticks_msec()
	$Waypoint.hide()
	if slot == 1:
		status.text = " G1 multiplayer | client | epoch %d | %.2f s | %d contacts\n WASD: drive %s G1   Esc: leave " % [
			epoch, time, contacts, robot_color()]


func robot_color() -> String:
	return "grey" if local_slot == 0 else "gold"


func send_checkpoint() -> void:
	var bytes := var_to_bytes({"primary": capture_checkpoint(), "second": second.capture_checkpoint()})
	var count := ceili(float(bytes.size()) / CHECKPOINT_CHUNK_BYTES)
	if count > MAX_CHECKPOINT_CHUNKS:
		push_error("G1 checkpoint exceeds the transport budget.")
		return
	for index in range(count):
		var start := index * CHECKPOINT_CHUNK_BYTES
		receive_checkpoint_chunk.rpc_id(ready_peer, epoch, sequence, index, count,
			bytes.slice(start, start + CHECKPOINT_CHUNK_BYTES))


@rpc("authority", "call_remote", "reliable")
func receive_checkpoint_chunk(packet_epoch: int, serial: int, index: int, count: int,
		bytes: PackedByteArray) -> void:
	if active_host or packet_epoch != epoch or serial <= last_checkpoint_sequence:
		return
	if count < 1 or count > MAX_CHECKPOINT_CHUNKS or index < 0 or index >= count:
		return
	if bytes.is_empty() or bytes.size() > CHECKPOINT_CHUNK_BYTES:
		return
	if index == 0:
		checkpoint_serial = serial
		checkpoint_next_chunk = 0
		checkpoint_chunks = count
		checkpoint_buffer.clear()
	if serial != checkpoint_serial or index != checkpoint_next_chunk or count != checkpoint_chunks:
		return
	checkpoint_buffer.append_array(bytes)
	checkpoint_next_chunk += 1
	if checkpoint_next_chunk != count:
		return
	var state: Variant = bytes_to_var(checkpoint_buffer)
	checkpoint_buffer.clear()
	if state is Dictionary and state.get("primary") is Dictionary and state.get("second") is Dictionary:
		checkpoint = state
		last_checkpoint_sequence = serial


func on_peer_disconnected(_id: int) -> void:
	ready_peer = 0
	if not active_host:
		host_unavailable = true
	remote_input = Vector3.ZERO
	last_input_sequence = -1


func on_host_migrated(_new_host: String, is_local_host: bool) -> void:
	if returning:
		return
	active_host = false
	epoch = epoch + 1 if is_local_host else 0
	host_unavailable = false
	ready_peer = 0
	sequence = 0
	pose_sequences = [-1, -1]
	last_pose_received_ms = 0
	last_checkpoint_sequence = -1
	last_input_sequence = -1
	last_pose_time = [-1.0, -1.0]
	remote_input = Vector3.ZERO
	blend_to = [[], []]
	if is_local_host:
		if not connected() or not multiplayer.is_server() or checkpoint.is_empty() or not restore_pair(checkpoint):
			return_to_lobby("Host lost and no compatible G1 checkpoint was available.")
			return
		active_host = true
		refresh()
		print("G1 MIGRATION RESTORED epoch=%d tick=%d" % [epoch, ticks])
	checkpoint.clear()


func on_match_ended(reason: String) -> void:
	return_to_lobby(reason, false)


func return_to_lobby(reason: String, leave_match := true) -> void:
	if returning:
		return
	returning = true
	print(reason)
	get_tree().set_meta("g1_lobby_notice", reason)
	if leave_match:
		await OmniManager.leave_match(reason)
	get_tree().change_scene_to_file(LOBBY)


func restore_pair(state: Dictionary) -> bool:
	var original := capture_checkpoint()
	if not restore_checkpoint(state.primary):
		return false
	if not second.restore_checkpoint(state.second):
		restore_checkpoint(original)
		return false
	refresh()
	second.refresh()
	return true


func dual_smoke() -> void:
	set_process(false)
	set_physics_process(false)
	for i in range(1500):
		simulate_step()
		second.simulate_step()
	var state := {"primary": capture_checkpoint(), "second": second.capture_checkpoint()}
	var bytes := var_to_bytes(state)
	if world.get_qpos()[0] < 0.7 or second.world.get_qpos()[0] < 0.7 or bytes.size() > CHECKPOINT_CHUNK_BYTES * MAX_CHECKPOINT_CHUNKS:
		push_error("G1 DUAL FAIL: walking or transport budget")
		get_tree().quit(1)
		return
	for i in range(500):
		simulate_step()
		second.simulate_step()
	var expected := [world.capture_state(), second.world.capture_state()]
	if not restore_pair(state):
		get_tree().quit(1)
		return
	for i in range(500):
		simulate_step()
		second.simulate_step()
	if expected != [world.capture_state(), second.world.capture_state()]:
		push_error("G1 DUAL FAIL: continuation differed")
		get_tree().quit(1)
		return
	print("G1 DUAL PASS: two walking robots, both checkpoints restored, %d bytes" % bytes.size())
	get_tree().quit()
