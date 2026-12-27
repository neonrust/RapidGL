import bpy
from bpy_extras import anim_utils
from mathutils import Matrix, Vector
import sys
import array
from sys import float_info
import math

PI = math.pi
float_max = float_info.max
float_min = float_info.min

bl_info = {
	"name": "Game Scene Exporter",
	"author": "André Jonsson",
	"version": (0, 5, 2),
	"blender": (5, 0, 0),
	"location": "File > Export > Game Scene",
	"category": "Import-Export",
}

log_fp = None
def log(*msg):
	print(*msg, file=log_fp)

GRID_SIZE = 2     # should be argument to exporter
NAME_LENGTH = 22  # max length std::string can store on the stack

option_y_up = False

def to_engine_space(point):
	if option_y_up:
		return Vector((point.x, point.z, -point.y))
	return point

def to_engine_scale(scale):
	if option_y_up:
		return Vector((scale.x, scale.z, scale.y))
	return scale

def fv(value, decimals:int|None=None) -> str:
	if isinstance(value, float):
		return '%g' % ((value if decimals is None else round(value, decimals)) + 0.0)  # + 0.0: no "-0"
	else:
		return ' '.join(( fv(v, decimals) for v in value ))

def iv(value, scale=1):
	return ' '.join(( '%d' % round(v*scale) for v in value ))

def wtag(fp, label, s):
	s = str(s)
	print('%-08s%02x%s' % (label[:8], len(s), s), file=fp)

def wbounds(fp, obj):
    # bbmin = [float_max, float_max, float_max]
    # bbmax = [float_min, float_min, float_min]
    # obj_pos = obj.location
    # vertices_world = [
    #     obj.matrix_world @ vertex.co - obj_pos
    #     for vertex in obj.data.vertices
    # ]
    # for corner in vertices_world:
    #     for axis in range(3):
    #         bbmin[axis] = min(bbmin[axis], corner[axis])
    #         bbmax[axis] = max(bbmax[axis], corner[axis])
    # wtag(fp, 'bounds', '%s to %s' % (fv(bbmin, 3), fv(bbmax, 3) ))
	return


def wscale(fp, obj):
	s = to_engine_scale(obj.scale)
	if s.x != 1 or s.y != 1 or s.z != 1:
		wtag(fp, 'scale', '%.3f %.3f %.3f' % (s.x, s.y, s.z))
	
def wgrid_or_pos(fp, obj):
	if is_on_grid(obj.location.x) and is_on_grid(obj.location.y) and is_on_grid(obj.location.z):
		wgrid_pos(fp, obj)
	else:
		wtag(fp, 'position', fv(to_engine_space(obj.location), 3))

def wgrid_pos(fp, obj):
	x, y, z = grid_of(obj)
	wtag(fp, 'grid', '%d %d %d' % (x, y, z))

def grid_of(obj, check_align=True):
	loc = to_engine_space(obj.location)
	if check_align:
		if not is_on_grid(loc.x) or not is_on_grid(loc.y) or not is_on_grid(loc.z):
			log('[%s] NOT GRID ALIGNED:' % obj.name, loc.x, loc.y, loc.z)

	# truncate location to grid squares (well, cubes)
	x = round(loc.x)//GRID_SIZE
	y = round(loc.y)//GRID_SIZE
	z = round(loc.z)//GRID_SIZE
	return x, y, z

def is_on_grid(value):
	diff = round(abs(value - round(value/float(GRID_SIZE))*float(GRID_SIZE)), 4)
	return diff < 0.05

array_index_names = [ 'x',  'y', 'z' ]
tag_prefix = { 'location': 'p', 'scale': 's', 'rotation_euler': 'o' }

def curve_data_name(curve):
	name = curve.data_path
	idx = curve.array_index
	if name not in tag_prefix:
		return None, None
	return (tag_prefix[name], array_index_names[idx])

def engine_channel(category, axis):
	'''map a Blender curve channel to the engine's: (axis, value transform)'''
	unit = degrees if category == 'o' else (lambda v: v)
	if not option_y_up or axis == 'x':
		return axis, unit
	# (x, y, z) -> (x, z, -y), for positions and euler angles alike (scale isn't negated)
	#   Blender's XYZ euler Rz(c)*Ry(b)*Rx(a) then becomes Ry(c)*Rz(-b)*Rx(a), i.e. the engine
	#   needs to compose the curves as glm::eulerAngleYZX(oy, oz, ox)
	if axis == 'z':
		return 'y', unit
	if category == 's':
		return 'z', unit
	return 'z', lambda v: -unit(v)

anim_serial = 0

def action_fcurves(adata):
	# Blender 5.x: F-curves live in the channelbag of the action's assigned slot
	if not adata or not adata.action:
		return []
	channelbag = anim_utils.action_get_channelbag_for_slot(adata.action, adata.action_slot)
	return channelbag.fcurves if channelbag else []

def wanim_keys(fp, obj):
	adata = obj.animation_data
	if not adata:
		return False

	anim_name = obj.get('animation', '').strip()
	if not anim_name:
		if not obj.get('button'):
			log('WARNING: %s has no "animation" property (animation will not work)' % obj.name)
		else:
			# generate a unique name
			global anim_serial
			anim_serial += 1
			anim_name = '%d%d' % (id(obj), anim_serial)

	wtag(fp, 'anim', anim_name)
	wtag(fp, 'animend', 'clamp')  # TODO: read from blender
	wtag(fp, 'animloop', 1)
	wtag(fp, 'animlen', anim_lengths[anim_name])

	if adata.action_influence != 1:
		log('WARNING: animation action influence is not 1.0: %s' % adata.action_influence)
	if adata.action_blend_type != 'REPLACE':
		log('WARNING: animation action blend type is not REPLACE: %s' % adata.action_blend_type)

	interpolation = 'BEZIER'

	for curve in action_fcurves(adata):
		category, axis = curve_data_name(curve)
		if category is None:
			log('WARNING: %s: unsupported animation curve: %s' % (obj.name, curve.data_path))
			continue
		if category == 'o' and obj.rotation_mode != 'XYZ':
			log('WARNING: %s: rotation mode must be XYZ euler, got %s' % (obj.name, obj.rotation_mode))
		axis, transform = engine_channel(category, axis)
		key = 'kf-%s%s' % (category, axis)

		for keyframe in curve.keyframe_points:
			if keyframe.interpolation != interpolation:
				log('WARNING: keyframe interpolation != %s' % interpolation)

			wanim_key_bezier(fp, key, keyframe, transform)

	return True

def wanim_key_bezier(fp, key, keyframe, transform):
	T, v = anim_timeline_value(keyframe.co)
	lhT, lhv = anim_timeline_value(keyframe.handle_left)
	rhT, rhv = anim_timeline_value(keyframe.handle_right)
	v = transform(v)
	lhv = transform(lhv)
	rhv = transform(rhv)

	wtag(fp, key, 'bz %g %s %g %s %g %s' % (
        lhT, fv(lhv, 3),
        T, fv(v, 3),
        rhT, fv(rhv, 3),
    ))


def anim_timeline_value(v):
    fps = bpy.context.scene.render.fps
    frame, value = v
    return round(frame/fps, 3), value

# ----------------------------------------------------------------------------

import re
serial_ptn = re.compile(r'\.\d{3}$')

walkable = set()
anim_lengths = {}

def degrees(rad):
	return rad*180/PI

def ori_angle(angle):
	return str(round(degrees(angle)) % 360)

# Blender (Z up) -> engine (Y up): (x, y, z) -> (x, z, -y)
Y_UP_CONVERSION = Matrix.Rotation(-PI/2, 3, 'X')

def engine_orientation(obj, mesh=True):
	'''euler angles (degrees) as expected by glm::eulerAngleXYZ(), i.e. Rx*Ry*Rz'''
	rot = obj.matrix_basis.decompose()[1].to_matrix()
	if option_y_up:
		if mesh:
			# mesh geometry is already converted to Y up (by the glTF export)
			rot = Y_UP_CONVERSION @ rot @ Y_UP_CONVERSION.transposed()
		else:
			# e.g. lights; the engine uses the same local axes as Blender (forward = -Z, tube along X)
			rot = Y_UP_CONVERSION @ rot
	# Blender calls the Rx*Ry*Rz product 'ZYX' order
	e = rot.to_euler('ZYX')
	return '%s %s %s' % (ori_angle(e.x), ori_angle(e.y), ori_angle(e.z))

def dump_mesh(fp, obj):
	linked_source = obj.data.library.name.replace('.blend', '')
	# don't know how to avoid serial numbering of the library name in Blender
	# chopping it off should result in the correct name
	linked_source = serial_ptn.sub('', linked_source)
	wtag(fp, 'MESH', linked_source)
	wgrid_or_pos(fp, obj)
	wscale(fp, obj)
	if obj.rotation_euler.x == 0 and obj.rotation_euler.y == 0:
		if obj.rotation_euler.z != 0:
			wtag(fp, 'ori', ori_angle(obj.rotation_euler.z))
	else:
		wtag(fp, 'ori', engine_orientation(obj))
	wbounds(fp, obj)
	if wanim_keys(fp, obj):
		# write initial values for 'position'
		# but! already written via 'grid' above
		#wtag(fp, 'position', fv(to_engine_space(obj.location), 2))
		# TODO: write initial "orientation" as well... but we can't use the same tag "orientation"
		pass


def dump_control(fp, obj):
	'''interactable objects'''
	linked_source = obj.data.library.name.replace('.blend', '')
	linked_source = serial_ptn.sub('', linked_source)
	wtag(fp, 'CONTROL', linked_source)
	wgrid_pos(fp, obj)
	wtag(fp, 'type', 'button')  # TODO: lever, knob, wheel, slider, etc...
	wtag(fp, 'position', fv(to_engine_space(obj.location), 2))
	wtag(fp, 'ori', fv(obj.rotation_euler, 3))
	wbounds(fp, obj)
	if obj.get('animation'):
		wtag(fp, 'anim', obj.get('animation'))
		wanim_keys(fp, obj)
	if obj.get('action'):
		wtag(fp, 'action', obj.get('action'))


AREA_LIGHT_TYPES = ('rect', 'disc', 'sphere', 'tube')

def game_light_type(light):
	'''the engine's light type of a Blender light (None if unsupported)'''
	if light.type == 'POINT':
		return light.game_light.point_shape.lower()  # point, sphere or tube
	if light.type == 'SUN':
		return 'directional'
	if light.type == 'SPOT':
		return 'spot'
	if light.type == 'AREA':
		if light.shape in ('SQUARE', 'RECTANGLE'):
			return 'rect'
		if light.shape == 'DISK':
			return 'disc'
	return None

def dump_light(fp, obj):
	light = obj.data
	light_type = game_light_type(light)
	if light_type is None:
		log('WARNING: %s: unsupported light: %s %s' % (obj.name, light.type, getattr(light, 'shape', '')))
		return

	wtag(fp, 'LIGHT', obj.name)
	wtag(fp, 'type', light_type)
	wtag(fp, 'color', iv(light.color, scale=255))
	# some made-up formula to make the light power similar in the engine :|
	wtag(fp, 'power', light.energy)#round(math.pow(light.energy/100, 0.5), 2)))
	wtag(fp, 'shadows', str(1 if light.use_shadow else 0))
	settings = light.game_light
	if light.use_shadow:
		wtag(fp, 'rangecmp', fv(settings.shadow_range_compression, 2))
	wtag(fp, 'contacts', str(1 if settings.contact_shadows else 0))
	wtag(fp, 'fog', fv(settings.fog, 2))
	if settings.flicker > 0:
		wtag(fp, 'flicker', fv(settings.flicker, 2))
	if light_type in AREA_LIGHT_TYPES:
		wtag(fp, 'surface', str(1 if settings.visible_surface else 0))
	# TODO: animation(s)

	if light_type != 'directional':
		wtag(fp, 'position', fv(to_engine_space(obj.location), 2))
	if light_type not in ('point', 'sphere'):
		wtag(fp, 'ori', engine_orientation(obj, mesh=False))

	if light_type == 'spot':
		# Blender's spot size is the full cone angle, the engine's is the half angle
		outer_angle = light.spot_size/2
		inner_angle = outer_angle*(1 - light.spot_blend)
		wtag(fp, 'angle', '%.3f %.3f' % (outer_angle, inner_angle))
	elif light_type == 'rect':
		size_y = light.size if light.shape == 'SQUARE' else light.size_y
		wtag(fp, 'size', fv((light.size, size_y), 2))
		wtag(fp, 'dblsided', str(1 if settings.double_sided else 0))
	elif light_type == 'disc':
		wtag(fp, 'radius', fv(light.size/2, 2))  # disk size is the diameter
		wtag(fp, 'dblsided', str(1 if settings.double_sided else 0))
	elif light_type == 'sphere':
		wtag(fp, 'radius', fv(light.shadow_soft_size, 2))
	elif light_type == 'tube':
		wtag(fp, 'radius', fv(settings.length/2, 2))  # the engine's tube "radius" is half its length
		wtag(fp, 'thick', fv(light.shadow_soft_size*2, 2))


def dump_spawn(fp, obj):
	spawn = obj.get('spawn')
	if not spawn:
		log('Object %s has empty "spawn" property' % obj.name)
		return

	wtag(fp, 'ENTITY', 'spawn')
	wtag(fp, 'type', spawn)
	wgrid_pos(fp, obj)
	wtag(fp, 'rotation', str(round(obj.rotation_euler.z*180/PI) % 360))


def dump_walkable(fp, obj):
	wtag(fp, 'WALKABLE', '')
	wgrid_pos(fp, obj)

def dump_trigger(fp, obj):
	center, extent, radius, warnings = trigger_bounds(obj)
	for warning in warnings:
		log('WARNING: trigger %s: %s' % (obj.name, warning), file=sys.stderr)

	shape = obj.game_trigger.shape
	wtag(fp, 'TRIGGER', obj.name)
	wtag(fp, 'bounds', TRIGGER_BOUNDS_NAME[shape])
	# position must come before the size tags (the loader uses it when reading them)
	wtag(fp, 'position', fv(to_engine_space(center), 2))
	if shape == 'BOX':
		extent = [abs(v) for v in to_engine_space(extent)] # the Y-up conversion negates one axis
		wtag(fp, 'extent', fv(extent, 2))
	elif shape == 'SPHERE':
		wtag(fp, 'radius', fv(radius, 2))
	elif shape == 'CYLINDER':
		wtag(fp, 'axis', fv(to_engine_space(extent), 2))  # bottom-to-top cap vector
		wtag(fp, 'radius', fv(radius, 2))

def dump_empty(fp, obj):
	name = obj.name
	if name[:5].lower() == 'spawn':
		dump_spawn(fp, obj)


def verify_walkable():
	if not walkable:
		log('NO WALKABLE')
		return False

	visited = set()

	def visit_all(walkable, start):
		w = set(walkable)
		try:
			w.remove(start)
		except KeyError:
			return

		visited.add(start)
		# visit neighbours
		visit_all(walkable, (w[0] + 1, w[1],     w[2]    ))
		visit_all(walkable, (w[0] - 1, w[1],     w[2]    ))
		visit_all(walkable, (w[0],     w[1] + 1, w[2]    ))
		visit_all(walkable, (w[0],     w[1] - 1, w[2]    ))
		visit_all(walkable, (w[0],     w[1],     w[2] + 1))
		visit_all(walkable, (w[0],     w[1],     w[2] - 1))

	start = list(walkable.pop())[0]
	visit_all(walkable, start)
	# TODO: also visit all at a teleporter destination
	unvisited = len(walkable) - len(visited)
	if unvisited:
		log('%d unvisited grids' % unvisited)
	return unvisited > 0

def collect_anim_lengths(obj):
	adata = obj.animation_data
	if not adata:
		return

	anim_name = obj.get('animation')
	if not anim_name:
		return

	last_time = 0
	for curve in action_fcurves(adata):
		for keyframe in curve.keyframe_points:
			last_time, _ = anim_timeline_value(keyframe.co)

	anim_lengths[anim_name] = max(anim_lengths.get(anim_name, 0), last_time)


def write_scene_data(fp, context, options=None):
	scene = bpy.context.scene
	current_frame = scene.frame_current
	scene.frame_set(0)

	try:
		return write_scene_data_wrapped(fp, context, options)
	finally:
		scene.frame_set(current_frame)

def write_scene_data_wrapped(fp, context, options=None):
	options = options or {}

	global walkable
	walkable = set()

	for obj in bpy.context.scene.objects:
		if obj.type == 'MESH':
			if obj.get('walkable') == True:
				walkable.add(grid_of(obj))
			else:
				# only linked objects
				is_linked = obj.data.library is not None
				if is_linked:
					collect_anim_lengths(obj)
	verify_walkable()

	only_visible = options.get('only-visible')

	hidden_skipped = 0

	for obj in bpy.context.scene.objects:
		if only_visible and not obj.visible_get():
			hidden_skipped += 1
			continue

		if obj.type == 'MESH':
			# only linked objects
			if obj.get('walkable') == True:
				dump_walkable(fp, obj)
			elif obj.get('button') == True:
				dump_control(fp, obj)
			else:
				is_linked = obj.data.library is not None
				if is_linked:
					dump_mesh(fp, obj)
				else:
					log('non-linked mesh ignored:', obj.name)
					# export as separate file?

		elif obj.type == 'LIGHT':
			log('dump_light:', obj.name)
			dump_light(fp, obj)

		elif obj.type == 'EMPTY':
			if obj.game_trigger.enabled:
				log('dump_trigger:', obj.name)
				dump_trigger(fp, obj)
			else:
				log('dump_empty:', obj.name)
				dump_empty(fp, obj)

	if hidden_skipped:
		log('Hidden objects skipped:', hidden_skipped)

	return {'FINISHED'}


# ExportHelper is a helper class, defines filename and
# invoke() function which calls the file selector.
from bpy_extras.io_utils import ExportHelper
from bpy.props import StringProperty, BoolProperty, EnumProperty, FloatProperty, PointerProperty
from bpy.types import Operator, Panel, PropertyGroup
import gpu
from gpu_extras.batch import batch_for_shader


class ExportGameScene(Operator, ExportHelper):
	bl_idname = "export_scene.game"
	bl_label = "Export Game Scene"

	# ExportHelper mix-in class uses this.
	filename_ext = ".scene"

	filter_glob: StringProperty(
		default="*%s" % filename_ext,
		options={'HIDDEN'},
		maxlen=255,  # Max internal buffer length, longer would be clamped.
	)

	# List of operator properties, the attributes will be assigned
	# to the class instance from the operator settings before calling.
	only_visible_setting: BoolProperty(
		name="Only visible",
		description="Export only visible objects",
		default=False,
	)
	y_up_setting: BoolProperty(
		name="Y up",
		description="Swap Y & Z axes",
		default=True,
	)

#	type: EnumProperty(
#		name="Example Enum",
#		description="Choose between two items",
#		items=(
#			('OPT_A', "First Option", "Description one"),
#			('OPT_B', "Second Option", "Description two"),
#		),
#		default='OPT_A',
#	)

	def execute(self, context):
		options = {
			'only-visible': self.only_visible_setting,
		}
		global option_y_up
		option_y_up = self.y_up_setting

		global log_fp
		with open(self.filepath + '.log', 'w') as log_fp:
			log(bl_info['name'], 'v%d.%d.%d' % bl_info['version'])
			log('Exporting:', self.filepath)
			
			with open(self.filepath, 'w') as fp:
				return write_scene_data(fp, context, options)


# Only needed if you want to add into a dynamic menu
def menu_func_export(self, context):
	self.layout.operator(ExportGameScene.bl_idname, text="Game Scene (.scene)")

# ----------------------------------------------------------------------------
# Game light types
#
# Blender only has point, sun, spot & area lights; the rest of the engine's types map onto those:
#   rect:   area light, square/rectangle shape
#   disc:   area light, disk shape (size is the diameter)
#   sphere: point light, radius = point light radius
#   tube:   point light, radius = point light radius, length along local X (drawn as an overlay)
# Sphere & tube light the viewport like a point light with a radius, which is about as close as Blender gets.

class GameLightSettings(PropertyGroup):
	point_shape: EnumProperty(
		name="Shape",
		description="Engine light type of a point light",
		items=(
			('POINT', "Point", "Point light"),
			('SPHERE', "Sphere", "Sphere light (uses the point light radius)"),
			('TUBE', "Tube", "Tube light along local X (uses the point light radius)"),
		),
		default='POINT',
	)
	length: FloatProperty(
		name="Length",
		description="Tube light length (along local X)",
		default=1.0,
		min=0.0,
		subtype='DISTANCE',
	)
	double_sided: BoolProperty(
		name="Double sided",
		description="Emit light from both sides (rect & disc lights)",
		default=False,
	)
	visible_surface: BoolProperty(
		name="Visible surface",
		description="Render the light's emitting surface (rect, disc, sphere & tube lights)",
		default=True,
	)
	fog: FloatProperty(
		name="Fog",
		description="Contribution to volumetric fog",
		default=1.0,
		min=0.0,
	)
	contact_shadows: BoolProperty(
		name="Contact shadows",
		description="Cast screen-space contact shadows",
		default=False,
	)
	shadow_range_compression: FloatProperty(
		name="Shadow range compression",
		default=1.0,
		min=0.0,
	)
	flicker: FloatProperty(
		name="Flicker",
		description="Flicker amount (0 = steady)",
		default=0.0,
		min=0.0,
	)


LIGHT_TYPE_ICONS = {
	'point': 'LIGHT_POINT',
	'directional': 'LIGHT_SUN',
	'spot': 'LIGHT_SPOT',
	'rect': 'LIGHT_AREA',
	'disc': 'LIGHT_AREA',
	'sphere': 'SHADING_SOLID',
	'tube': 'MESH_CYLINDER',
}

class DATA_PT_game_light(Panel):
	bl_label = "Game Light"
	bl_space_type = 'PROPERTIES'
	bl_region_type = 'WINDOW'
	bl_context = 'data'

	@classmethod
	def poll(cls, context):
		return context.light is not None

	def draw(self, context):
		layout = self.layout
		light = context.light
		settings = light.game_light

		light_type = game_light_type(light)
		box = layout.box()
		if light_type:
			box.label(text="Exports as: %s" % light_type.upper(), icon=LIGHT_TYPE_ICONS[light_type])
		else:
			box.alert = True
			box.label(text="Unsupported (ellipse area light)", icon='ERROR')

		if light.type == 'POINT':
			layout.prop(settings, 'point_shape', expand=True)
			if settings.point_shape != 'POINT':
				layout.prop(light, 'shadow_soft_size', text="Radius")
			if settings.point_shape == 'TUBE':
				layout.prop(settings, 'length')
		elif light.type == 'AREA':
			# same as Blender's own area light shape: square/rectangle -> rect, disk -> disc
			layout.prop(light, 'shape')
			if light_type in ('rect', 'disc'):
				layout.prop(settings, 'double_sided')

		if light_type in AREA_LIGHT_TYPES:
			layout.prop(settings, 'visible_surface')
		layout.prop(settings, 'fog')
		layout.prop(settings, 'flicker')
		layout.prop(settings, 'contact_shadows')
		row = layout.row()
		row.enabled = light.use_shadow
		row.prop(settings, 'shadow_range_compression')


class OBJECT_OT_add_game_light(Operator):
	bl_idname = "object.add_game_light"
	bl_label = "Add Game Light"
	bl_options = {'REGISTER', 'UNDO'}

	light_type: EnumProperty(
		items=(
			('SPHERE', "Sphere", ""),
			('TUBE', "Tube", ""),
			('DISC', "Disc", ""),
		),
	)

	def execute(self, context):
		if self.light_type == 'DISC':
			bpy.ops.object.light_add(type='AREA')
			light = context.active_object.data
			light.shape = 'DISK'
		else:
			bpy.ops.object.light_add(type='POINT')
			light = context.active_object.data
			light.game_light.point_shape = self.light_type
			light.shadow_soft_size = 0.25 if self.light_type == 'SPHERE' else 0.05
		return {'FINISHED'}


def menu_func_add_light(self, context):
	self.layout.separator()
	self.layout.operator(OBJECT_OT_add_game_light.bl_idname, text="Sphere (game)", icon='LIGHT_POINT').light_type = 'SPHERE'
	self.layout.operator(OBJECT_OT_add_game_light.bl_idname, text="Tube (game)", icon='LIGHT_POINT').light_type = 'TUBE'
	# a disc is just an area light with disk shape (rect is a plain area light)
	self.layout.operator(OBJECT_OT_add_game_light.bl_idname, text="Disc (game)", icon='LIGHT_AREA').light_type = 'DISC'


def tube_outline(radius, length, segments=16):
	'''line segments (pairs of points) of a tube along local X'''
	half = length/2
	ring = [ Vector((0, math.cos(2*PI*i/segments)*radius, math.sin(2*PI*i/segments)*radius)) for i in range(segments) ]
	lines = []
	for x in (-half, half):
		offset = Vector((x, 0, 0))
		for i in range(segments):
			lines += [ ring[i] + offset, ring[(i + 1) % segments] + offset ]
	for i in range(0, segments, segments//4):
		lines += [ ring[i] + Vector((-half, 0, 0)), ring[i] + Vector((half, 0, 0)) ]
	return lines

def draw_tube_lights():
	coords = []
	for obj in bpy.context.scene.objects:
		if obj.type == 'LIGHT' and game_light_type(obj.data) == 'tube' and obj.visible_get():
			m = obj.matrix_world
			coords += [ m @ v for v in tube_outline(obj.data.shadow_soft_size, obj.data.game_light.length) ]
	if not coords:
		return

	shader = gpu.shader.from_builtin('UNIFORM_COLOR')
	batch = batch_for_shader(shader, 'LINES', {'pos': coords})
	shader.uniform_float('color', (1.0, 0.85, 0.4, 1.0))
	batch.draw(shader)

_draw_handle = None


class VIEW3D_GGT_tube_light_length(bpy.types.GizmoGroup):
	'''arrow at the +X end of the active tube light, dragging it changes its length'''
	bl_idname = "VIEW3D_GGT_tube_light_length"
	bl_label = "Tube Light Length"
	bl_space_type = 'VIEW_3D'
	bl_region_type = 'WINDOW'
	bl_options = {'3D', 'PERSISTENT'}

	@classmethod
	def poll(cls, context):
		obj = context.object
		return obj is not None and obj.type == 'LIGHT' and game_light_type(obj.data) == 'tube'

	def setup(self, context):
		def get_half_length():
			return bpy.context.object.data.game_light.length/2

		def set_half_length(value):
			bpy.context.object.data.game_light.length = max(0.0, value*2)

		gz = self.gizmos.new('GIZMO_GT_arrow_3d')
		gz.target_set_handler('offset', get=get_half_length, set=set_half_length)
		gz.color = 1.0, 0.85, 0.4
		gz.alpha = 0.6
		gz.color_highlight = 1.0, 1.0, 0.7
		gz.alpha_highlight = 1.0
		self.length_gizmo = gz

	def refresh(self, context):
		obj = context.object
		# arrows point along their local +Z; turn it to point along the tube's local +X
		self.length_gizmo.matrix_basis = obj.matrix_world.normalized() @ Matrix.Rotation(PI/2, 4, 'Y')

# ----------------------------------------------------------------------------
# Game triggers
#
# A trigger is an empty with game_trigger.enabled; its shape is defined like Blender's own empty
# display shapes, i.e. size = Empty "Size" * scale (default size 1 = 2x2x2, one grid cube):
#   box:      cube empty, axis-aligned in the engine (rotation is locked; a rotated box exports its bounds)
#   sphere:   sphere empty, radius = size
#   cylinder: along local Z, radius = size, height = 2*size (no such empty shape, drawn as an overlay)

# enum items are stored by index in .blend files: only append
TRIGGER_SHAPE_ITEMS = (
	('BOX', "Box", "Axis-aligned box", 'MESH_CUBE', 0),
	('SPHERE', "Sphere", "Sphere", 'MESH_UVSPHERE', 1),
	('CYLINDER', "Cylinder", "Cylinder along local Z", 'MESH_CYLINDER', 2),
)
TRIGGER_ICONS = { item[0]: item[3] for item in TRIGGER_SHAPE_ITEMS }
TRIGGER_EMPTY_DISPLAY = { 'BOX': 'CUBE', 'SPHERE': 'SPHERE', 'CYLINDER': 'PLAIN_AXES' }
TRIGGER_BOUNDS_NAME = { 'BOX': 'aabb', 'SPHERE': 'sphere', 'CYLINDER': 'cylinder' }


def trigger_settings_update(self, context):
	'''match the empty's display to the trigger shape'''
	obj = self.id_data
	if self.enabled:
		obj.empty_display_type = TRIGGER_EMPTY_DISPLAY[self.shape]
	# the engine's boxes are axis-aligned
	obj.lock_rotation = [ self.enabled and self.shape == 'BOX' ]*3


class GameTriggerSettings(PropertyGroup):
	enabled: BoolProperty(
		name="Game Trigger",
		description="Export this empty as a trigger",
		default=False,
		update=trigger_settings_update,
	)
	shape: EnumProperty(
		name="Shape",
		items=TRIGGER_SHAPE_ITEMS,
		default='BOX',
		update=trigger_settings_update,
	)


def is_axis_aligned(m3):
	return all(max(abs(v) for v in col.normalized()) > 0.9999 for col in m3.col)

def trigger_bounds(obj):
	'''trigger shape in Blender world-space: center, extent (box size, or cylinder axis), radius, warnings'''
	m3 = obj.matrix_world.to_3x3()
	center = obj.matrix_world.translation.copy()
	size = obj.empty_display_size
	shape = obj.game_trigger.shape
	extent, radius, warnings = None, None, []

	if shape == 'BOX':
		# world-space bounds of the box (the same box when it's not rotated)
		extent = Vector([ 2*size*sum(abs(v) for v in row) for row in m3 ])
		if not is_axis_aligned(m3):
			warnings.append("AABB rotated: using its axis-aligned bounds")
	elif shape == 'SPHERE':
		scales = [ col.length for col in m3.col ]
		radius = size*max(scales)
		if max(scales) - min(scales) > 1e-4*max(scales):
			warnings.append("Non-uniform scale: using largest radius")
	elif shape == 'CYLINDER':
		extent = m3 @ Vector((0, 0, 2*size))
		rx, ry = m3.col[0].length, m3.col[1].length
		radius = size*max(rx, ry)
		if abs(rx - ry) > 1e-4*max(rx, ry):
			warnings.append("X & Y scale differ: using largest radius")

	return center, extent, radius, warnings


class DATA_PT_game_trigger(Panel):
	bl_label = "Game Trigger"
	bl_space_type = 'PROPERTIES'
	bl_region_type = 'WINDOW'
	bl_context = 'data'

	@classmethod
	def poll(cls, context):
		obj = context.object
		return obj is not None and obj.type == 'EMPTY'

	def draw_header(self, context):
		self.layout.prop(context.object.game_trigger, 'enabled', text="")

	def draw(self, context):
		layout = self.layout
		obj = context.object
		settings = obj.game_trigger

		if not settings.enabled:
			layout.label(text="Not a trigger (tick the box to make it one)")
			return

		box = layout.box()
		box.label(text="Exports as: %s TRIGGER" % TRIGGER_BOUNDS_NAME[settings.shape].upper(), icon=TRIGGER_ICONS[settings.shape])

		layout.prop(settings, 'shape', expand=True)
		layout.prop(obj, 'empty_display_size', text="Size")

		center, extent, radius, warnings = trigger_bounds(obj)
		col = layout.column(align=True)
		if settings.shape == 'BOX':
			col.label(text="Extent: %s" % ' × '.join('%.2f' % v for v in extent))
		elif settings.shape == 'SPHERE':
			col.label(text="Radius: %.2f" % radius)
		elif settings.shape == 'CYLINDER':
			col.label(text="Radius: %.2f   Height: %.2f" % (radius, extent.length))
		for warning in warnings:
			row = col.row()
			row.alert = True
			row.label(text=warning, icon='ERROR')


class OBJECT_OT_add_game_trigger(Operator):
	bl_idname = "object.add_game_trigger"
	bl_label = "Add Game Trigger"
	bl_options = {'REGISTER', 'UNDO'}

	shape: EnumProperty(name="Shape", items=TRIGGER_SHAPE_ITEMS)

	def execute(self, context):
		bpy.ops.object.empty_add(type=TRIGGER_EMPTY_DISPLAY[self.shape], radius=1.0)
		obj = context.active_object
		obj.name = "Trigger"
		obj.game_trigger.shape = self.shape
		obj.game_trigger.enabled = True
		return {'FINISHED'}


class VIEW3D_MT_game_trigger_add(bpy.types.Menu):
	bl_idname = "VIEW3D_MT_game_trigger_add"
	bl_label = "Game Trigger"

	def draw(self, context):
		for shape, name, _, icon, _ in TRIGGER_SHAPE_ITEMS:
			self.layout.operator(OBJECT_OT_add_game_trigger.bl_idname, text=name, icon=icon).shape = shape


def menu_func_add_trigger(self, context):
	self.layout.separator()
	self.layout.menu(VIEW3D_MT_game_trigger_add.bl_idname, icon='MESH_CUBE')


# cylinder along Z = tube outline (along X) rotated
TRIGGER_CYLINDER_OUTLINE = Matrix.Rotation(-PI/2, 4, 'Y')

def draw_trigger_cylinders():
	context = bpy.context
	theme = context.preferences.themes[0].view_3d
	active = context.view_layer.objects.active

	lines = {}  # color -> coords
	for obj in context.scene.objects:
		if obj.type != 'EMPTY' or not obj.game_trigger.enabled or obj.game_trigger.shape != 'CYLINDER' or not obj.visible_get():
			continue
		# same colors as Blender's own empties
		if obj.select_get():
			color = theme.object_active if obj == active else theme.object_selected
		else:
			color = getattr(theme, 'empty', (0.0, 0.0, 0.0))
		size = obj.empty_display_size
		m = obj.matrix_world @ TRIGGER_CYLINDER_OUTLINE
		lines.setdefault(tuple(color), []).extend(m @ v for v in tube_outline(size, 2*size, segments=32))
	if not lines:
		return

	shader = gpu.shader.from_builtin('UNIFORM_COLOR')
	gpu.state.depth_test_set('LESS_EQUAL')  # hidden behind geometry, like the other empties
	for color, coords in lines.items():
		batch = batch_for_shader(shader, 'LINES', {'pos': coords})
		shader.uniform_float('color', (*color, 1.0))
		batch.draw(shader)
	gpu.state.depth_test_set('NONE')


def draw_overlays():
	overlay = getattr(bpy.context.space_data, 'overlay', None)
	if overlay is not None and not (overlay.show_overlays and overlay.show_extras):
		return
	draw_tube_lights()
	draw_trigger_cylinders()

# ----------------------------------------------------------------------------
# Add assets as library overrides
#
# Blender's asset import methods are Link/Append/Append (Reuse Data)/Pack; a plain linked object
# can't be moved, so it needs a library override (Object > Library Override > Make). This does
# both in one go: right-click an asset in the Asset Browser > "Add with Library Override".
# The mesh data stays linked (which is what dump_mesh() expects).

def add_asset_override(context, blend_path, id_type, name):
	'''link an object or collection asset and add it as an editable library override at the
	3D cursor, in the active collection; returns the added top-level objects'''
	attr = 'objects' if id_type == 'OBJECT' else 'collections'
	relative = context.preferences.filepaths.use_relative_paths and bool(bpy.data.filepath)
	with bpy.data.libraries.load(blend_path, link=True, relative=relative) as (data_from, data_to):
		setattr(data_to, attr, [name])
	linked = getattr(data_to, attr)[0]
	if linked is None:
		return []

	# (without do_fully_editable they're "system overrides", greyed out in the UI)
	override = linked.override_hierarchy_create(context.scene, context.view_layer, do_fully_editable=True)

	# it ends up in the scene collection; move it to the active collection, like a regular add
	target = context.view_layer.active_layer_collection.collection
	cursor = context.scene.cursor.location
	if id_type == 'OBJECT':
		if target not in override.users_collection:
			for collection in list(override.users_collection):
				collection.objects.unlink(override)
			target.objects.link(override)
		override.location = cursor
		return [override]

	if target != context.scene.collection:
		for parent in [ context.scene.collection, *bpy.data.collections ]:
			if parent.library is None and any(child == override for child in parent.children):
				parent.children.unlink(override)
		target.children.link(override)
	objects = [ obj for obj in override.all_objects if obj.parent is None ]
	offset = cursor - override.instance_offset
	for obj in objects:
		obj.location += offset
	return objects


class OBJECT_OT_add_asset_override(Operator):
	'''Link the selected assets and add them as editable library overrides, at the 3D cursor'''
	bl_idname = "object.add_asset_override"
	bl_label = "Add with Library Override"
	bl_options = {'REGISTER', 'UNDO'}

	@classmethod
	def poll(cls, context):
		return bool(getattr(context, 'selected_assets', None))

	def execute(self, context):
		added = []
		for asset in context.selected_assets:
			if asset.local_id is not None:
				self.report({'WARNING'}, "%s is in this file, nothing to link" % asset.name)
			elif asset.id_type not in ('OBJECT', 'COLLECTION'):
				self.report({'WARNING'}, "%s: only objects and collections can be added" % asset.name)
			else:
				added += add_asset_override(context, asset.full_library_path, asset.id_type, asset.name)
		if not added:
			return {'CANCELLED'}

		for obj in context.view_layer.objects:
			obj.select_set(False)
		for obj in added:
			obj.select_set(True)
		context.view_layer.objects.active = added[0]
		return {'FINISHED'}


class WM_OT_reload_all_libraries(Operator):
	'''Reload all linked libraries from disk, e.g. after saving changes to an asset file
	(linked data is only read when first linked, or when the file is opened)'''
	bl_idname = "wm.reload_all_libraries"
	bl_label = "Reload All Libraries"

	@classmethod
	def poll(cls, context):
		return len(bpy.data.libraries) > 0

	def execute(self, context):
		reloaded, missing = 0, []
		for library in list(bpy.data.libraries):
			if library.is_missing:
				missing.append(library.name)
			else:
				library.reload()
				reloaded += 1
		if missing:
			self.report({'WARNING'}, "Reloaded %d libraries; missing: %s" % (reloaded, ', '.join(missing)))
		else:
			self.report({'INFO'}, "Reloaded %d libraries" % reloaded)
		return {'FINISHED'}


def menu_func_asset_override(self, context):
	self.layout.separator()
	self.layout.operator(OBJECT_OT_add_asset_override.bl_idname, icon='LIBRARY_DATA_OVERRIDE')
	self.layout.operator(WM_OT_reload_all_libraries.bl_idname, icon='FILE_REFRESH')

def menu_func_reload_libraries(self, context):
	self.layout.separator()
	self.layout.operator(WM_OT_reload_all_libraries.bl_idname, icon='FILE_REFRESH')

# ----------------------------------------------------------------------------
# glTF exporter hook
#
# Picked up by Blender's glTF exporter from any enabled add-on. Together with the exporter's
# "Keep Original" option (glTF Separate format) and Images: Automatic (Images: None drops all
# textures), textures aren't written to disk, and this
# strips the image URIs down to the file name; the engine knows where its textures are.

class GameGltfSettings(PropertyGroup):
	texture_names_only: BoolProperty(
		name="Texture file names only",
		description="Write only the file name of each texture, no path (requires \"Keep Original\" and Images other than None)",
		default=True,
	)
	triangulate_ngons: BoolProperty(
		name="Triangulate n-gons",
		description="Triangulate faces with more than 4 corners while exporting, so tangents can be calculated. "
			"The meshes themselves are left untouched (requires \"Apply Modifiers\")",
		default=True,
	)


def draw_gltf_export_options(context, layout):
	'''drawn by the glTF exporter in its export dialog'''
	settings = context.scene.game_gltf
	header, body = layout.panel("GAME_PT_gltf_export_options", default_closed=False)
	header.label(text="Game Engine")
	if body:
		body.prop(settings, 'texture_names_only')
		operator = getattr(context.space_data, 'active_operator', None)
		if settings.texture_names_only and operator is not None:
			if not getattr(operator, 'export_keep_originals', True):
				body.label(text="Needs \"Keep Original\"", icon='INFO')
			if getattr(operator, 'export_image_format', 'AUTO') == 'NONE':
				body.label(text="Needs Images: Automatic (Material)", icon='INFO')
		body.prop(settings, 'triangulate_ngons')
		if settings.triangulate_ngons and operator is not None and not getattr(operator, 'export_apply', True):
			body.label(text="Needs \"Apply Modifiers\" (Mesh)", icon='INFO')


class glTF2ExportUserExtension:
	def __init__(self):
		# one instance is created per export
		self.texture_names_only = bpy.context.scene.game_gltf.texture_names_only

	def gather_image_hook(self, gltf2_image, *args):
		if not self.texture_names_only:
			return
		uri = gltf2_image.uri
		if isinstance(uri, str):  # i.e. a reference to an original file, not image data to be written
			gltf2_image.uri = uri.rsplit('/', 1)[-1]


# Blender's tangent calculation (MikkTSpace) only handles triangles and quads, so the exporter
# drops tangents for any mesh with n-gons. While exporting, such objects get a temporary
# Triangulate modifier (n-gons only; quads are left as they are, keeping the triangulation
# normal map bakes used). The exporter evaluates modifiers only with "Apply Modifiers".
# Objects that already have modifiers get one too, since bevel/boolean etc. can create n-gons;
# objects without modifiers and without n-gons are left alone, so they still share mesh data.

EXPORT_TRIANGULATE_NAME = "Triangulate n-gons (game export, temporary)"

def has_ngons(mesh):
	count = len(mesh.polygons)
	if count == 0:
		return False
	corners = array.array('i', bytes(4*count))
	mesh.polygons.foreach_get('loop_total', corners)
	return max(corners) > 4

def remove_export_triangulation():
	for obj in bpy.data.objects:
		if obj.type == 'MESH' and obj.library is None:
			modifier = obj.modifiers.get(EXPORT_TRIANGULATE_NAME)
			if modifier is not None:
				obj.modifiers.remove(modifier)

def glTF2_pre_export_callback(export_settings):
	'''called by the glTF exporter (for any enabled add-on), before it reads the scene'''
	remove_export_triangulation()  # left over if an earlier export failed (the post callback doesn't run then)
	if not bpy.context.scene.game_gltf.triangulate_ngons:
		return
	apply = export_settings.get('gltf_apply', False)
	needs_apply, has_shape_keys = [], []
	for obj in bpy.data.objects:
		if obj.type != 'MESH' or obj.library is not None or not obj.users_scene:
			continue
		modified = len(obj.modifiers) > 0
		ngons = has_ngons(obj.data)
		if not apply:
			if ngons:
				needs_apply.append(obj.name)
			continue
		if not modified and not ngons:
			continue
		if not modified and obj.data.shape_keys is not None:
			# with any modifier, the exporter drops the shape keys (morph targets)
			has_shape_keys.append(obj.name)
			continue
		modifier = obj.modifiers.new(EXPORT_TRIANGULATE_NAME, 'TRIANGULATE')
		modifier.min_vertices = 5  # n-gons only
		modifier.keep_custom_normals = True
		modifier.use_pin_to_last = True
		modifier.show_expanded = False

	log = export_settings['log']
	if needs_apply:
		log.warning('N-gons not triangulated, no tangents (needs "Apply Modifiers"): %s' % ', '.join(needs_apply), popup=True)
	if has_shape_keys:
		log.warning('N-gons not triangulated, no tangents (has shape keys, which a modifier would drop): %s' % ', '.join(has_shape_keys), popup=True)

def glTF2_post_export_callback(export_settings):
	remove_export_triangulation()

# ----------------------------------------------------------------------------

classes = (
	ExportGameScene,
	GameLightSettings,
	DATA_PT_game_light,
	OBJECT_OT_add_game_light,
	VIEW3D_GGT_tube_light_length,
	GameTriggerSettings,
	DATA_PT_game_trigger,
	OBJECT_OT_add_game_trigger,
	VIEW3D_MT_game_trigger_add,
	OBJECT_OT_add_asset_override,
	WM_OT_reload_all_libraries,
	GameGltfSettings,
)

GLTF_EXPORT_SECTION = "Game Engine"

# Register and add to the "file selector" menu (required to use fv for quick access).
def register():
	for cls in classes:
		bpy.utils.register_class(cls)
	bpy.types.Light.game_light = PointerProperty(type=GameLightSettings)
	bpy.types.Object.game_trigger = PointerProperty(type=GameTriggerSettings)
	bpy.types.Scene.game_gltf = PointerProperty(type=GameGltfSettings)
	bpy.types.TOPBAR_MT_file_export.append(menu_func_export)
	bpy.types.VIEW3D_MT_light_add.append(menu_func_add_light)
	bpy.types.VIEW3D_MT_add.append(menu_func_add_trigger)
	bpy.types.ASSETBROWSER_MT_context_menu.append(menu_func_asset_override)
	bpy.types.TOPBAR_MT_file_external_data.append(menu_func_reload_libraries)

	global _draw_handle
	_draw_handle = bpy.types.SpaceView3D.draw_handler_add(draw_overlays, (), 'WINDOW', 'POST_VIEW')

	try:
		from io_scene_gltf2 import exporter_extension_layout_draw
		exporter_extension_layout_draw[GLTF_EXPORT_SECTION] = draw_gltf_export_options
	except ImportError:
		print('glTF exporter not available; no export options added')


def unregister():
	global _draw_handle
	if _draw_handle is not None:
		bpy.types.SpaceView3D.draw_handler_remove(_draw_handle, 'WINDOW')
		_draw_handle = None

	try:
		from io_scene_gltf2 import exporter_extension_layout_draw
		exporter_extension_layout_draw.pop(GLTF_EXPORT_SECTION, None)
	except ImportError:
		pass

	bpy.types.TOPBAR_MT_file_external_data.remove(menu_func_reload_libraries)
	bpy.types.ASSETBROWSER_MT_context_menu.remove(menu_func_asset_override)
	bpy.types.VIEW3D_MT_add.remove(menu_func_add_trigger)
	bpy.types.VIEW3D_MT_light_add.remove(menu_func_add_light)
	bpy.types.TOPBAR_MT_file_export.remove(menu_func_export)
	del bpy.types.Scene.game_gltf
	del bpy.types.Object.game_trigger
	del bpy.types.Light.game_light
	for cls in reversed(classes):
		bpy.utils.unregister_class(cls)

if __name__ == "__main__":
	register()
