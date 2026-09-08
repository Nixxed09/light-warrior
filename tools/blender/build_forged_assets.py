"""Original forged-art kit. Run with Blender 4.5 --background --python this_file.

Metre-scale construction; grip-origin weapons; baked PBR atlas per mesh. Only owns
assets/generated/forged-v1. No source rigs, old assets or live scenes are modified.
"""
import bpy
import bmesh
import json
import math
import random
from pathlib import Path
from mathutils import Vector

OUT = Path(__file__).resolve().parents[2] / 'assets/generated/forged-v1'
OUT.mkdir(parents=True, exist_ok=True)
random.seed(81026)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = 1.0
scene.render.engine = 'CYCLES'
scene.cycles.samples = 24
scene.cycles.use_denoising = True
scene.render.bake.margin = 12
scene.world = bpy.data.worlds.new('Forge studio')
scene.world.use_nodes = True
scene.world.node_tree.nodes['Background'].inputs[0].default_value = (.12, .15, .20, 1)
scene.world.node_tree.nodes['Background'].inputs[1].default_value = .35
parts = []
records = []


def surface(name, dark, light, metallic, rough, grain, bump):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    mat.use_fake_user = True  # Keep editable procedural originals in the .blend.
    n, links = mat.node_tree.nodes, mat.node_tree.links
    p = n.get('Principled BSDF')
    p.inputs['Metallic'].default_value = metallic
    noise = n.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value = grain
    noise.inputs['Detail'].default_value = 3.5
    coord = n.new('ShaderNodeTexCoord')
    links.new(coord.outputs['Object'], noise.inputs['Vector'])
    ramp = n.new('ShaderNodeValToRGB')
    ramp.color_ramp.elements[0].position = .22
    ramp.color_ramp.elements[0].color = (*dark, 1)
    ramp.color_ramp.elements[1].position = .78
    ramp.color_ramp.elements[1].color = (*light, 1)
    links.new(noise.outputs['Fac'], ramp.inputs[0])
    links.new(ramp.outputs['Color'], p.inputs['Base Color'])
    remap = n.new('ShaderNodeMapRange')
    remap.inputs['To Min'].default_value = rough - .08
    remap.inputs['To Max'].default_value = min(.98, rough + .08)
    links.new(noise.outputs['Fac'], remap.inputs[0])
    links.new(remap.outputs[0], p.inputs['Roughness'])
    b = n.new('ShaderNodeBump')
    b.inputs['Strength'].default_value = .28
    b.inputs['Distance'].default_value = bump
    links.new(noise.outputs['Fac'], b.inputs['Height'])
    links.new(b.outputs['Normal'], p.inputs['Normal'])
    return mat


steel = surface('Forged brushed steel', (.19, .23, .27), (.48, .53, .57), .92, .31, 180, .0007)
edge = surface('Honed steel bevels', (.42, .47, .50), (.66, .69, .72), .95, .22, 250, .0002)
brass = surface('Aged brass fittings', (.15, .09, .032), (.43, .28, .09), .82, .40, 90, .001)
leather = surface('Oxblood brown leather', (.017, .009, .006), (.075, .035, .019), 0, .68, 220, .0014)
stone = surface('Warm weathered limestone', (.21, .20, .17), (.46, .43, .35), 0, .84, 32, .004)
stone_dark = surface('Recessed limestone', (.12, .13, .12), (.28, .28, .24), 0, .90, 45, .005)
crystal = surface('Blue mineral', (.025, .19, .24), (.11, .50, .58), .25, .24, 28, .0006)


def finish(obj, mat, bevel=0, smooth=False):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.remove_doubles(bm, verts=list(bm.verts), dist=.000001)
    bmesh.ops.dissolve_degenerate(bm, edges=list(bm.edges), dist=.000001)
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.materials.append(mat)
    bpy.context.view_layer.objects.active = obj
    if bevel:
        mod = obj.modifiers.new('Manufactured edge radius', 'BEVEL')
        mod.width = bevel
        mod.segments = 3
        bpy.ops.object.modifier_apply(modifier=mod.name)
    for face in obj.data.polygons:
        face.use_smooth = smooth
    if smooth:
        mod = obj.modifiers.new('Face weighted normals', 'WEIGHTED_NORMAL')
        mod.keep_sharp = True
        bpy.ops.object.modifier_apply(modifier=mod.name)
    parts.append(obj)
    return obj


def mesh(name, verts, faces, mat, bevel=0, smooth=False):
    data = bpy.data.meshes.new(name)
    data.from_pydata(verts, [], faces)
    data.update()
    obj = bpy.data.objects.new(name, data)
    scene.collection.objects.link(obj)
    return finish(obj, mat, bevel, smooth)


def lathe(name, profile, mat, sides=48, angle0=0, span=math.tau, bevel=0):
    # Profile traces a closed solid section: outer wall -> inner wall -> underside.
    closed = abs(span - math.tau) < 1e-5
    count = sides if closed else sides + 1
    verts = [(r * math.cos(angle0 + span * i / sides), r * math.sin(angle0 + span * i / sides), z)
             for r, z in profile for i in range(count)]
    faces = []
    for row in range(len(profile)):
        nxt = (row + 1) % len(profile)
        for i in range(sides):
            j = (i + 1) % count
            faces.append((row * count + i, row * count + j, nxt * count + j, nxt * count + i))
    if not closed:
        faces += [tuple(i * count for i in reversed(range(len(profile)))),
                  tuple(i * count + count - 1 for i in range(len(profile)))]
    return mesh(name, verts, faces, mat, bevel, True)


def box(name, location, dimensions, mat, bevel=.008):
    bpy.ops.mesh.primitive_cube_add(size=1, location=location)
    obj = bpy.context.object
    obj.name = name
    obj.dimensions = dimensions
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return finish(obj, mat, bevel, True)


def tube(name, points, radius, mat):
    curve = bpy.data.curves.new(name, 'CURVE')
    curve.dimensions = '3D'
    curve.resolution_u = 1
    curve.bevel_depth = radius
    curve.bevel_resolution = 2
    curve.use_fill_caps = True
    spline = curve.splines.new('POLY')
    spline.points.add(len(points) - 1)
    for p, co in zip(spline.points, points): p.co = (*co, 1)
    obj = bpy.data.objects.new(name, curve)
    scene.collection.objects.link(obj)
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.convert(target='MESH')
    return finish(bpy.context.object, mat, smooth=True)


def grip(length, radius):
    lathe('Tapered leather grip', [(radius*.85, -length/2), (radius, -.03), (radius*.85, length/2), (0, length/2), (0, -length/2)], leather, 24)
    turns = length / .020
    pts = []
    for i in range(int(turns*32)+1):
        t = i/(int(turns*32))
        a = t * turns * math.tau
        r = radius*(.85 + .15*math.sin(t*math.pi))
        pts.append((r*math.cos(a), r*math.sin(a), -length/2 + t*length))
    tube('Spiral wrapped leather seam', pts, .0018, leather)
    for z in (-length/2, length/2):
        lathe('Grip ferrule', [(radius*1.05,z-.009),(radius*1.05,z+.009),(0,z+.009),(0,z-.009)], brass,32,bevel=.002)


def blade():
    # Cross-section has sharp edges, broad bevels and a recessed central fuller.
    section = [(-1,0),(-.55,-1),(-.19,-.74),(.19,-.74),(.55,-1),(1,0),(.55,1),(.19,.74),(-.19,.74),(-.55,1)]
    rows = [(.14,.042,.010),(.23,.044,.010),(.76,.033,.007),(.94,.020,.005),(1.055,.0007,.0007)]
    verts = [(x*w,y*d,z) for z,w,d in rows for x,y in section]
    faces = [tuple(reversed(range(10)))]
    for row in range(len(rows)-1):
        for i in range(10): faces.append((row*10+i,row*10+(i+1)%10,(row+1)*10+(i+1)%10,(row+1)*10+i))
    faces.append(tuple((len(rows)-1)*10+i for i in range(10)))
    obj = mesh('Fullered tapered steel blade',verts,faces,steel,.0005)
    obj.data.materials.append(edge)
    for p in obj.data.polygons:
        if abs(p.normal.x) > .20: p.material_index = 1
    # A dark, narrow inset on each face makes the fuller read at game distance.
    for y in (-.0075,.0075):
        box('Fuller shadow', (0,y,.49), (.012,.001,.56), steel,.0004)


def sword():
    grip(.24,.023)
    blade()
    verts=[]
    for x,z,h in [(-.20,.10,.015),(-.17,.125,.019),(-.075,.151,.019),(0,.157,.028),(.075,.151,.019),(.17,.125,.019),(.20,.10,.015)]:
        verts.extend([(x,-.022,z-h),(x,.022,z-h),(x,.022,z+h),(x,-.022,z+h)])
    faces=[(3,2,1,0)]
    for row in range(6):
        for i in range(4): faces.append((row*4+i,row*4+(i+1)%4,(row+1)*4+(i+1)%4,(row+1)*4+i))
    faces.append((24,25,26,27))
    mesh('Swept crossguard',verts,faces,brass,.004,True)
    lathe('Faceted counterweight pommel',[(0,-.187),(.028,-.180),(.035,-.15),(.026,-.127),(0,-.12)],brass,12,bevel=.002)
    lathe('Steel pommel crown',[(0,-.19),(.022,-.184),(.021,-.176),(0,-.176)],steel,12,bevel=.001)


def hammer():
    grip(.32,.027)
    lathe('Ash haft steel sleeve',[(.023,.16),(.021,.66),(0,.66),(0,.16)],steel,24,bevel=.002)
    for z in (.19,.30,.41,.52):
        lathe('Haft reinforcing collar',[(.028,z-.012),(.028,z+.012),(0,z+.012),(0,z-.012)],brass,24,bevel=.002)
    box('Forged hammer body',(0,0,.67),(.40,.16,.19),steel,.025)
    for x in (-.21,.21):
        box('Striking face',(x,0,.67),(.065,.195,.225),edge,.014)
        box('Head brass binding',(x*.72,0,.67),(.026,.172,.204),brass,.005)
    box('Central socket',(0,0,.67),(.10,.182,.205),brass,.01)
    for y in (-.095,.095):
        obj=lathe('Socket rivet',[(.017,0),(.017,.012),(0,.016),(0,0)],steel,12,bevel=.002)
        obj.rotation_euler[0]=math.pi/2 if y<0 else -math.pi/2
        obj.location=(0,y,.67)
    lathe('Hammer counterweight',[(0,-.205),(.034,-.194),(.037,-.17),(.03,-.155),(0,-.155)],brass,12,bevel=.002)


def reliquary():
    # Individual masonry voussoirs have visible joints and chipped silhouettes.
    for tier,(z0,z1,r0,r1,segments) in enumerate([(0,.16,1.12,1.10,12),(.17,.29,.96,.94,12),(.30,.66,.77,.69,10),(.67,.78,.84,.88,12)]):
        for i in range(segments):
            a=math.tau*(i+.5*(tier%2))/segments
            inner = .64 if tier == 3 else .30
            obj=lathe(f'Masonry course {tier} stone {i}',[(r0,z0),(r1,z1),(inner,z1),(inner,z0)],stone,8,a+.009,math.tau/segments-.018,.007)
            # Whole blocks vary subtly; moving individual post-bevel vertices
            # creates thin splinters instead of plausible stone wear.
            obj.location.z = random.uniform(-.002, .002)
    lathe('Recessed carved bowl',[(.79,.78),(.78,.87),(.72,.92),(.64,.89),(.56,.76),(.26,.70),(.26,.66),(.72,.67)],stone,64,bevel=.008)
    lathe('Basin dark inset',[(.56,.765),(.26,.715),(0,.715),(0,.69),(.56,.73)],stone_dark,64)
    for z,r in ((.31,.775),(.64,.71),(.80,.79)):
        lathe('Bronze moulding',[(r,z-.010),(r+.009,z),(r,z+.01),(r-.008,z)],brass,80)
    # Eight fluted side panels with separate trim and recessed centres.
    for i in range(10):
        a=math.tau*(i+.5)/10
        for delta in (-.16,0,.16):
            points=[((.779-(z-.32)*.22)*math.cos(a+delta),(.779-(z-.32)*.22)*math.sin(a+delta),z) for z in (.33,.40,.56,.63)]
            tube('Carved vertical fluting',points,.008,stone_dark)
    lathe('Cradle foundation',[(.26,.63),(.29,.66),(.29,.70),(.24,.72),(0,.72),(0,.63)],brass,32,bevel=.005)
    for i in range(4):
        a=i*math.pi/2+math.pi/4
        pts=[(r*math.cos(a),r*math.sin(a),z) for r,z in ((.23,.70),(.30,.80),(.29,.96),(.20,1.11),(.14,1.14))]
        tube('Swept crystal cradle prong',pts,.026,brass)
    lathe('Crystal seat',[(.11,.91),(.19,.93),(.17,.97),(.09,.97)],steel,24,bevel=.004)


def gem():
    verts=[]
    for z,r in ((-.20,.015),(-.12,.115),(.11,.105),(.25,.008)):
        verts.extend([(r*math.cos(i*math.tau/6),r*math.sin(i*math.tau/6),z) for i in range(6)])
    faces=[tuple(reversed(range(6)))]
    for j in range(3):
        for i in range(6):faces.append((j*6+i,j*6+(i+1)%6,(j+1)*6+(i+1)%6,(j+1)*6+i))
    faces.append(tuple(range(18,24)))
    mesh('Cut blue mineral',verts,faces,crystal,.001)


def bake(obj, folder, name, resolution):
    bpy.context.view_layer.objects.active=obj
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(60),island_margin=.016)
    bpy.ops.object.mode_set(mode='OBJECT')
    if any(not math.isfinite(c) for uv in obj.data.uv_layers.active.data for c in uv.uv):
        raise RuntimeError('Non-finite UVs: ' + name)
    images={}
    for kind in ('BaseColor','Roughness','Normal','Metallic'):
        img=bpy.data.images.new(name+'_'+kind,width=resolution,height=resolution,alpha=False)
        img.colorspace_settings.name='sRGB' if kind=='BaseColor' else 'Non-Color'
        restores=[]
        for slot in obj.material_slots:
            mat=slot.material
            nodes,links=mat.node_tree.nodes,mat.node_tree.links
            node=nodes.new('ShaderNodeTexImage');node.image=img;nodes.active=node
            if kind=='Metallic':
                out=nodes.get('Material Output')
                old=out.inputs['Surface'].links[0].from_socket
                emit=nodes.new('ShaderNodeEmission')
                m=nodes.get('Principled BSDF').inputs['Metallic'].default_value
                emit.inputs['Color'].default_value=(m,m,m,1)
                links.new(emit.outputs[0],out.inputs['Surface'])
                restores.append((mat,out,old,emit))
        if kind=='BaseColor':
            bpy.ops.object.bake(type='DIFFUSE',pass_filter={'COLOR'})
        elif kind=='Metallic':bpy.ops.object.bake(type='EMIT')
        else:bpy.ops.object.bake(type=kind.upper())
        for mat,out,old,emit in restores:
            mat.node_tree.links.new(old,out.inputs['Surface']);mat.node_tree.nodes.remove(emit)
        img.filepath_raw=str(folder/(name+'_'+kind+'.png'));img.file_format='PNG';img.save()
        images[kind]=img
    baked=bpy.data.materials.new('M_'+name+'_Baked');baked.use_nodes=True
    n,l=baked.node_tree.nodes,baked.node_tree.links;p=n.get('Principled BSDF')
    for kind,img in images.items():
        t=n.new('ShaderNodeTexImage');t.image=img;t.label=kind
        if kind=='Normal':
            normal=n.new('ShaderNodeNormalMap');l.new(t.outputs['Color'],normal.inputs['Color']);l.new(normal.outputs[0],p.inputs['Normal'])
        else:l.new(t.outputs['Color'],p.inputs[{'BaseColor':'Base Color'}.get(kind,kind)])
    obj.data.materials.clear();obj.data.materials.append(baked)
    for face in obj.data.polygons:face.material_index=0


def camera(location,target,ortho):
    bpy.ops.object.camera_add(location=location)
    cam=bpy.context.object
    cam.rotation_euler=(Vector(target)-cam.location).to_track_quat('-Z','Y').to_euler()
    cam.data.type='ORTHO';cam.data.ortho_scale=ortho;scene.camera=cam
    return cam


def light(location,power,size):
    bpy.ops.object.light_add(type='AREA',location=location)
    obj=bpy.context.object;obj.data.energy=power;obj.data.shape='DISK';obj.data.size=size
    obj.rotation_euler=(Vector((0,0,.5))-obj.location).to_track_quat('-Z','Y').to_euler()


for name,builder,res in [('SM_LW_ForgedSword',sword,1024),('SM_LW_ForgedHammer',hammer,1024),('SM_LW_StoneReliquary',reliquary,2048),('SM_LW_ReliquaryCrystal',gem,512)]:
    for obj in list(scene.objects):bpy.data.objects.remove(obj,do_unlink=True)
    for mat in (steel,edge,brass,leather,stone,stone_dark,crystal):
        for node in list(mat.node_tree.nodes):
            if node.type == 'TEX_IMAGE':mat.node_tree.nodes.remove(node)
    bpy.data.orphans_purge(do_recursive=True)
    parts.clear()
    folder=OUT/name;folder.mkdir(exist_ok=True)
    builder()
    bpy.ops.object.select_all(action='DESELECT')
    for obj in parts:obj.select_set(True)
    bpy.context.view_layer.objects.active=parts[0]
    if len(parts)>1:bpy.ops.object.join()
    obj=bpy.context.object;obj.name=name
    scene.cursor.location=(0,0,0)
    bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
    # Resolve normals after joining ring sections and bevelled geometry.
    bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.mesh.normals_make_consistent(inside=False);bpy.ops.object.mode_set(mode='OBJECT')
    # Bake and export the SAME triangles/tangent basis. Letting FBX/UE choose
    # different diagonals on the carved ring caps produces spiky normal shading.
    triangulate=obj.modifiers.new('Game topology before baking','TRIANGULATE')
    bpy.ops.object.modifier_apply(modifier=triangulate.name)
    bake(obj,folder,name,res)
    obj.data.calc_loop_triangles()
    record={'name':name,'dimensions_m':list(obj.dimensions),'triangles':len(obj.data.loop_triangles),'vertices':len(obj.data.vertices),'texture_resolution':res,'origin':'grip centre' if 'Forged' in name else 'base' if 'Reliquary'==name.split('_')[-1] else 'local construction origin','normal_convention':'OpenGL +Y; UE import must flip green','source':'original Blender geometry and procedural baked materials'}
    records.append(record)
    # FBX contains the game mesh only, at real-world scale; no preview lights/cam.
    bpy.ops.export_scene.fbx(filepath=str(folder/(name+'.fbx')),use_selection=True,object_types={'MESH'},apply_scale_options='FBX_SCALE_ALL',axis_forward='-Y',axis_up='Z',mesh_smooth_type='FACE',use_mesh_modifiers=True,use_tspace=True,add_leaf_bones=False,bake_anim=False,path_mode='STRIP')
    if name=='SM_LW_StoneReliquary':camera((3.1,-4.2,2.9),(0,0,.55),2.95)
    elif name=='SM_LW_ReliquaryCrystal':camera((.5,-.8,.4),(0,0,.03),.65)
    else:camera((1.4,-3.6,1.55),(0,0,.42),1.55)
    light((2,-3,4),650,3);light((-2,-1,2),500,2);light((0,2,3),850,2)
    light((0,-4,.8),450,4)
    scene.render.resolution_x=1200;scene.render.resolution_y=1200;scene.render.resolution_percentage=100
    scene.render.image_settings.file_format='PNG';scene.render.filepath=str(folder/'preview.png')
    scene.render.film_transparent=False
    # Packed maps keep the source usable on the owner's other computer.
    for img in bpy.data.images:
        if img.type=='IMAGE' and img.filepath:img.pack()
    bpy.ops.wm.save_as_mainfile(filepath=str(folder/'source.blend'))
    bpy.ops.render.render(write_still=True)
    (folder/'asset_metadata.json').write_text(json.dumps(record,indent=2)+'\n',encoding='utf-8')
    print('LW_FORGED_ASSET_DONE '+json.dumps(record),flush=True)
(OUT/'asset_metadata.json').write_text(json.dumps({'assets':records,'blender':bpy.app.version_string,'rebuild':'tools/blender/build_forged_assets.py'},indent=2)+'\n',encoding='utf-8')
