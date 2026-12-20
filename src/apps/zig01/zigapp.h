#pragma once

#include "core_app.h"

#include "common.h"
#include "camera_view.h"
#include "entity_factory.h"
#include "input_bind.h"
#include "sample_window.h"
#include "scene.h"
#include "skybox.h"
#include "ssbo.h"
#include "shader.h"
#include "lights.h"
#include "buffer_binds.h"
#include "rendertarget_2d.h"
#include "rendertarget_cube.h"
#include "game_time.h"
#include "gl_timer.h"
#include "pp_bloom.h"
#include "pp_gaussian_blur_fixed.h"
#include "pp_volumetrics.h"
#include "pp_tonemapping.h"
#include "pp_ao.h"
#include "shadow_atlas.h"
#include "light_manager.h"
#include "zig_scene.h"
#include "container_types.h"

#include <memory>
#include <trigger_state.h>
#include <vector>

enum struct BlendMode
{
	Replace,
	Add,
	Subtract,
	Alpha,
};

class CrawlerController;

class ZigApp : public RGL::CoreApp
{
public:
	ZigApp();
	~ZigApp();

	void parse_arguments(const std::vector<std::string_view> args) override;

    void init_app()                override;
    void input()                   override;
	void update(std::chrono::nanoseconds frame_time) override;
    void render()                  override;
    void render_gui()              override;

	void debug_message(GLenum type, std::string_view severity, std::string_view message) const;

private:
	void calculateShadingClusterGrid();
	void prepareClusterBuffers();
	void createLights();
	void updateLightsSSBOs();

	void bindScreenRenderTarget();
	void HdrEquirectangularToCubemap(const std::shared_ptr<RGL::RenderTarget::Cube> & cubemap_rt, const std::shared_ptr<RGL::Texture2D> & m_equirectangular_map);
	void IrradianceConvolution      (const std::shared_ptr<RGL::RenderTarget::Cube> & cubemap_rt);
	void PrefilterEnvCubemap        (const std::shared_ptr<RGL::RenderTarget::Cube>& cubemap_rt);
    void PrecomputeIndirectLight    (const std::filesystem::path & hdri_map_filepath);
	void PrecomputeBRDF             (const std::shared_ptr<RGL::RenderTarget::Texture2d>& rt);

	void collectRelevantLights(const RGL::CameraView &view);
	void cullScene(const RGL::CameraView &CameraView, RGL::QueryResult &pvs);
	void renderScene(const glm::mat4 &view_projection, RGL::Shader &shader, RGL::MaterialCtrl matCtrl=RGL::UseMaterials);
	void renderDepth(const glm::mat4 &view_projection, RGL::RenderTarget::Texture2d &target, const glm::ivec4 &rect={0,0,0,0});
	void renderShadowMaps();
	void renderSceneShadow(const RGL::QueryResult &objects, uint16_t shadow_idx, uint_fast8_t slot_idx, bool dynamic_only=false);
	void renderShading(const RGL::CameraView &CameraView);
	void renderLightGeometry();
	void downloadAffectingLightSet();
	void draw2d(const RGL::Texture &texture, BlendMode mode=BlendMode::Replace); // TODO: move to CoreApp
	void draw2d(const RGL::Texture &source, RGL::RenderTarget::Texture2d &target, BlendMode blend=BlendMode::Replace); // TODO: move to CoreApp
	void draw2d(const RGL::Texture &texture, const glm::uvec2 &top_left, const glm::uvec2 &bottom_right); // TODO: move to CoreApp
	void generateRandomAngles(RGL::Texture3D &texture, uint32_t size);
	void loadScene(std::string_view name);

	void debugDrawLine(const glm::vec3 &p1, const glm::vec3 &p2, const glm::vec4 &color={1,1,1,1});
	void debugDrawLine(const glm::uvec2 &p1, const glm::uvec2 &p2, const glm::vec4 &color={1,1,1,1}, float thickness=1.f);
	void debugDrawRect(const glm::uvec2 &top_left, const glm::uvec2 &size, const glm::vec4 &color, float thickness);
	void debugDrawNumber(uint32_t number, const glm::uvec2 &bottom_left, float height=20.f, const glm::vec4 &color=glm::vec4(1), float thickness=1.f);
	void debugDrawSphere(const glm::vec3 &center, float radius, const glm::vec4 &color={1,1,1,1});
	void debugDrawSphere(const glm::vec3 &center, float radius, size_t stacks, size_t slices, const glm::vec4 &color={1,1,1,1});
	void debugDrawIcon(const glm::vec3 &position, const RGL::Texture2D &icon, float size=20.f, const glm::vec4 &color={1,1,1,1});
	void debugDrawSpotLight(const GPULight &light, const glm::vec4 &color={1,1,1,1});
	void debugDrawSceneBounds();
	void debugDrawLightMarkers();
	void debugDrawClusterGrid();

private:
	RGL::World _world;
	RGL::EntityFactory _factory;
	RGL::LightManager _light_mgr;
	ZigScene _scene;

	RGL::ShadowAtlas _shadow_atlas;
	RGL::Texture2D _contact_shadow_buffer;

	RGL::QueryResult _cameraPvs;

	std::vector<LightIndex>   _lightsPvs;  // basically all lights within theoretical range
	dense_map<uint32_t, std::tuple<std::shared_ptr<const RGL::StaticModel>, RGL::MaterialCSet, RGL::InstanceAttributes>> _lightModels;

	RGL::CameraView m_camera;
	float m_camera_fov { 80.f };  // UI only; the camera entity's CameraPerspective is the real value
	glm::mat4 m_cluster_projection { 0.f };  // the projection the shading cluster grid was last generated for

	std::shared_ptr<RGL::RenderTarget::Cube>   m_env_cubemap_rt;
	std::shared_ptr<RGL::RenderTarget::Cube>   m_irradiance_cubemap_rt;
	std::shared_ptr<RGL::RenderTarget::Cube>   m_prefiltered_env_map_rt;
	std::shared_ptr<RGL::RenderTarget::Texture2d> m_brdf_lut_rt;
	// RGL::RenderTarget::Texture2d _shadow_atlas;

    std::shared_ptr<RGL::Shader> m_equirectangular_to_cubemap_shader;
    std::shared_ptr<RGL::Shader> m_irradiance_convolution_shader;
    std::shared_ptr<RGL::Shader> m_prefilter_env_map_shader;
    std::shared_ptr<RGL::Shader> m_precompute_brdf;

    /// Clustered shading variables.
    std::shared_ptr<RGL::Shader> m_depth_prepass_shader;
    std::shared_ptr<RGL::Shader> m_generate_clusters_shader;
	std::shared_ptr<RGL::Shader> m_find_nonempty_clusters_shader;
	std::shared_ptr<RGL::Shader> m_collect_nonempty_clusters_shader;
    std::shared_ptr<RGL::Shader> m_cull_lights_shader;
    std::shared_ptr<RGL::Shader> m_clustered_pbr_shader;
	std::shared_ptr<RGL::Shader> m_shadow_depth_shader;

	std::shared_ptr<RGL::Shader> m_light_geometry_shader;
	std::shared_ptr<RGL::Shader> m_line_draw_shader;
	std::shared_ptr<RGL::Shader> m_2d_line_shader;
	std::shared_ptr<RGL::Shader> m_2d_rect_shader;
	std::shared_ptr<RGL::Shader> m_2d_7segment_shader;
	std::shared_ptr<RGL::Shader> m_icon_shader;
	std::shared_ptr<RGL::Shader> m_imgui_depth_texture_shader;
	std::shared_ptr<RGL::Shader> m_imgui_3d_texture_shader;
	std::shared_ptr<RGL::Shader> m_fsq_shader;

	// std::unique_ptr<CrawlerController> _crawler;

	// GLuint m_depth_tex2D_id;
	// GLuint m_depth_pass_fbo_id;
	RGL::RenderTarget::Texture2d m_depth_pass_rt;

	GLuint _empty_vao;

	uint32_t   m_cluster_block_size;      // The size of a cluster in screen space.(pixels, x-axis)
	glm::uvec3 m_cluster_resolution;             // 3D dimensions of the cluster grid.
	float      m_near_k;                       // ( 1 + ( 2 * tan( fov * 0.5 ) / ClusterGridDim.y ) ) // Used to compute the near plane for clusters at depth k.
	float      m_log_cluster_res_y;               // 1.0f / log( NearK )  // Used to compute the k index of the cluster from the view depth of a pixel sample.
	uint32_t   m_cluster_count { 0 };


	LightID _pov_light_id { NO_LIGHT_ID };
	float _pov_light_distance { 0.5f };
	bool  m_debug_cluster_geom           = false;
	bool  m_debug_clusters_occupancy     = false;
	bool  m_debug_tile_occupancy         = false;
	float m_debug_coverlay_blend         = 0.7f;
	bool _debug_colorize_shadows         = false;
	bool _debug_colorize_contact_shadows = false;

	glm::vec3 _ambient_radiance          = { 0.15f, 0.15f, 0.15f };
	float _ibl_strength                  = 1.f;
	float _ibl_specular_strength         = .26f;
	float _ambient_occlusion_scale       = 1.f;
	float m_shadow_occlusion             = 1.f;//0.8f;
	bool  _shadow_contacts               = false;
	float _shadow_contact_max_ray_length = 0.06f;
	float _shadow_contact_max_zdiff      = 0.05f;
	float _shadow_bias_constant          = 0.0000f;
	bool  _shadow_cull_face_front        = false;

	bool   m_draw_surface_lights_geometry  = true;

	bool   m_debug_draw_aabb             = false;
	bool   m_debug_draw_light_markers    = false;
	bool   m_debug_draw_cluster_grid     = false;
	GLuint m_debug_draw_vbo              = 0;


	float _sun_size { 1.f };               // only affects the visible disc in the sky

	RGL::buffer::Storage<AABB>       m_cluster_aabb_ssbo;
	RGL::buffer::Storage<uint>       m_cluster_discovery_ssbo;
	RGL::buffer::Storage<glm::uvec3> m_cull_lights_args_ssbo;
	RGL::buffer::Storage<IndexRange> m_cluster_light_ranges_ssbo;
	RGL::buffer::Storage<uint>       m_cluster_all_lights_index_ssbo;
	RGL::buffer::ReadBack<uint, 32>  m_affecting_lights_bitfield_ssbo;
	dense_set<uint>                  _affecting_lights;
	RGL::buffer::Storage<uint>       _relevant_lights_index_ssbo;
	RGL::buffer::Mapped<ShadowSlotInfo, MAX_POINT_LIGHTS + MAX_SPOT_LIGHTS + MAX_RECT_LIGHTS> m_shadow_map_slots_ssbo;

    /// Rect lights variables
    std::shared_ptr<RGL::Texture2D> m_ltc_amp_lut;
    std::shared_ptr<RGL::Texture2D> m_ltc_mat_lut;
	// std::shared_ptr<RGL::Texture2DArray> _csm_shadow_maps;
	RGL::Texture3D _random_angles;

	RGL::TriggerState _triggerState;

	// Tonemapping variables
	RGL::RenderTarget::Texture2d _rt;
	RGL::RenderTarget::Texture2d _pp_low_rt;
	RGL::RenderTarget::Texture2d _pp_full_rt;
	RGL::Texture2D _pp_ao_result;
	RGL::PP::Tonemapping m_tmo_pp;
	float m_gamma;
	RGL::PP::Volumetrics m_volumetrics_pp;
	RGL::RenderTarget::Texture2d _final_rt;

	float _ibl_mip_level;
	// TODO: need to test with actual HDR jpeg xl image (converting from hdr wasn't successful)
	std::string_view m_hdr_maps_names[6] = {
		"../black.hdr",
		"colorful_studio_2k.hdr",
		"phalzer_forest_01_2k.hdr",
		"sunset_fairway_2k.hdr",
		"rogland_clear_night_2k.hdr",
		"citrus_orchard_puresky_2k.hdr",
	};
	uint8_t m_current_hdr_map_idx = 0;

	RGL::SkyBox _skybox;
	RGL::PP::Bloom m_bloom_pp;
	RGL::PP::BlurFixed<3.f> m_blur3_pp;
	RGL::PP::GroundTruthAmbientOcclusion m_gtao_pp;

	RGL::seconds_f _running_time { 0 };

	RGL::ActionBind _exit_shortcut;
	RGL::ActionBind _debug_ui_shortcut;
	RGL::ActionBind _screenshot_shortcut;
	RGL::ActionBind _toggle_volumetrics_shortcut;
	RGL::ActionBind _toggle_bloom_shortcut;
	RGL::ActionBind _toggle_ao_shortcut;

	float m_bloom_threshold;
	float m_bloom_knee;
    float m_bloom_intensity;
    float m_bloom_dirt_intensity;

	float _fog_strength;
	float _fog_density;
	float _fog_blend_weight;

	// shadow pass polygon offset (factor, units), one for each face culling mode.
	//   culling front faces stores the back faces, which need to be pulled towards the light (i.e. negative)
	//   to not leak light where they intersect a receiver (e.g. the base of an object)
	glm::vec2 _polygon_offset_cull_front { -1.f, 0.f };
	glm::vec2 _polygon_offset_cull_back  { 1.f, 0.f };
	// shadow lookup normal offset, in texels, one for each face culling mode.
	//   culling back faces stores the lit faces, which the receivers are then offset away from (instead of a depth bias).
	//   ~1 for the 2x2 HW PCF, ~1.5 for the wider kernels (sampleShadow5/9)
	float _shadow_normal_offset_cull_front { 0.f };
	float _shadow_normal_offset_cull_back  { 1.f };

	SampleWindow<std::chrono::microseconds, 30> m_cull_scene_time;
	SampleWindow<std::chrono::microseconds, 30> m_depth_time;
	SampleWindow<std::chrono::microseconds, 30> m_ao_time;
	SampleWindow<std::chrono::microseconds, 30> m_cluster_find_time;
	SampleWindow<std::chrono::microseconds, 30> m_cluster_index_time;
	SampleWindow<std::chrono::microseconds, 30> m_light_cull_time;
	SampleWindow<std::chrono::microseconds, 30> m_shadow_alloc_time;
	SampleWindow<std::chrono::microseconds, 30> m_shadow_time;
	SampleWindow<std::chrono::microseconds, 30> m_shading_time;
	SampleWindow<std::chrono::microseconds, 30> m_skybox_time;
	SampleWindow<std::chrono::microseconds, 30> m_volumetrics_cull_time;
	SampleWindow<std::chrono::microseconds, 30> m_volumetrics_inject_time;
	SampleWindow<std::chrono::microseconds, 30> m_volumetrics_accum_time;
	SampleWindow<std::chrono::microseconds, 30> m_volumetrics_render_time;
	SampleWindow<std::chrono::microseconds, 30> m_tonemap_time;
	SampleWindow<std::chrono::microseconds, 30> m_debug_draw_time;

	// SampleWindow<std::chrono::microseconds, 30> m_pp_blur_time;
	size_t _shadow_map_atlas_slots_rendered;
	size_t _shadow_maps_rendered;

	string_map<RGL::GLTimer<4>> _gl_timers;

	RGL::Texture2DArray _light_icons;
	bool _debug_ui_enabled { false };

	std::string _sceneFile { "Z1R020" };
};

namespace color
{
// Convert HSV to RGB:
// https://en.wikipedia.org/wiki/HSL_and_HSV#From_HSV
// @param Hue         [0, 360)
// @param Saturation  [0, 1]
// @param Value       [0, 1]
inline glm::vec3 hsv(float hue, float sat, float value)
{
	const auto C = value * sat;
	const auto m = value - C;
	const auto H2 = hue / 60.0f;
	const auto X = C * (1.0f - std::abs(std::fmod(H2, 2.f) - 1.f));

	glm::vec3 RGB { m };

	switch(static_cast<int>(H2) % 6)
	{
	case 0: RGB += glm::vec3{ C, X, 0 }; break;
	case 1: RGB += glm::vec3{ X, C, 0 }; break;
	case 2: RGB += glm::vec3{ 0, C, X }; break;
	case 3: RGB += glm::vec3{ 0, X, C }; break;
	case 4: RGB += glm::vec3{ X, 0, C }; break;
	case 5: RGB += glm::vec3{ C, 0, X }; break;
	}
	return RGB;
}

} // color
