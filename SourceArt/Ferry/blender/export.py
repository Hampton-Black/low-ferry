# Export local, centred modules. Set dressing and game collision are separate.
stats = {}
for name, (ob, loc) in parts.items():
    mesh = ob.data
    corners = np.empty(len(mesh.vertices) * 3, np.float32)
    mesh.vertices.foreach_get("co", corners)
    a = corners.reshape(-1, 3)
    a[:, 1] *= -1
    stats[name] = dict(
        tris=len(mesh.loop_triangles),
        slots=[m.name for m in mesh.materials],
        bounds=[a.min(0).tolist(), a.max(0).tolist()],
        at=list(loc),
    )
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(
        filepath=str(art / (name + ".fbx")),
        check_existing=False,
        use_selection=True,
        object_types={"MESH"},
        apply_unit_scale=True,
        global_scale=1.0,
        apply_scale_options="FBX_SCALE_NONE",
        axis_forward="-Y",
        axis_up="Z",
        use_space_transform=True,
        use_mesh_modifiers=False,
        mesh_smooth_type="FACE",
        use_tspace=True,
        use_triangles=True,
        bake_anim=False,
        embed_textures=False,
        path_mode="STRIP",
        use_custom_props=False,
        colors_type="LINEAR",
        prioritize_active_color=True,
    )
for name, (ob, loc) in parts.items():
    ob.location = B(loc)
