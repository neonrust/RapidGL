#include "zigapp.h"

#include "gl_lookup.h"
#include "gui/gui.h"   // IWYU pragma: keep

// #include "implot.h"

#include "filesystem.h"
#include "component/camera.h"
#include "component/movement.h"
#include "component/light_general.h"
#include "component/light_spot.h"
#include "component/transform.h"
#include "system/camera_system.h"
#include <ranges>

#include "ImGuizmo.h"

using namespace std::literals;

using namespace RGL;


void ImGui_ImageEx(ImTextureID texture_id, ImVec2 size, ImVec2 uv1, ImVec2 uv0, GLuint shader_id);

void visualize_3d_texture(const Texture3D &t3, RenderTarget::Texture2d &out, Shader &shader);


inline ImVec2 operator + (const ImVec2 &A, const ImVec2 &B)
{
	return { A.x + B.x, A.y + B.y };
}

inline ImVec2 operator * (const ImVec2 &A, float grid_size)
{
	return { A.x * grid_size, A.y * grid_size };
}

inline ImVec2 operator / (const ImVec2 &A, float div)
{
	return { A.x / div, A.y / div };
}

void ZigApp::render_gui()
{
	ImGuizmo::BeginFrame();

	/* This method is responsible for rendering GUI using ImGUI. */

	/*
	 * It's possible to call render_gui() from the base class.
	 * It renders performance info overlay.
	 */
	CoreApp::render_gui();

	if(not _debug_ui_enabled)
		return;

	/* Create your own GUI using ImGUI here. */
	ImVec2 window_pos       = ImVec2(float(Window::width()) - 10.f, 10.f);
	ImVec2 window_pos_pivot = ImVec2(1.0f, 0.0f);

	ImGui::SetNextWindowPos(window_pos, ImGuiCond_Always, window_pos_pivot);
	ImGui::SetNextWindowSize({ 400, 1024 });

#define ROW() ImGui::TableNextRow();
#define COL(n) ImGui::TableSetColumnIndex(n)
#define TIMING(label, time) ROW();\
COL(0); ImGui::Text(label); \
COL(1); ImGui::Text("%4ld µs", (time).count())

	if(ImGui::BeginTable("Timings", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_Resizable))
	{
		ImGui::TableSetupColumn("Phase",    ImGuiTableColumnFlags_WidthFixed);
		ImGui::TableSetupColumn("Duration", ImGuiTableColumnFlags_WidthFixed);
		ImGui::TableHeadersRow();

		TIMING("Culling",  m_cull_scene_time.average());
		TIMING("Z-pass", m_depth_time.average());
		TIMING("AO", m_ao_time.average());

		TIMING("Shadow", m_shadow_time.average() + m_shadow_alloc_time.average());
		TIMING("  alloc", m_shadow_alloc_time.average());
		TIMING("  render", m_shadow_time.average());

		TIMING("Clusters", m_cluster_find_time.average() + m_cluster_index_time.average() + m_light_cull_time.average());
		TIMING("  find", m_cluster_find_time.average());
		TIMING("  collect", m_cluster_index_time.average());
		TIMING("  cull", m_light_cull_time.average());

		TIMING("Shading", m_shading_time.average());
		TIMING("Skybox", m_skybox_time.average());

		if(m_volumetrics_pp.enabled())
		{
			TIMING("Volumetrics", m_volumetrics_cull_time.average() + m_volumetrics_inject_time.average() + m_volumetrics_accum_time.average() + m_volumetrics_render_time.average());
			TIMING("  cull", m_volumetrics_cull_time.average());
			TIMING("  inject", m_volumetrics_inject_time.average());
			TIMING("  accum",  m_volumetrics_accum_time.average());
			TIMING("  render", m_volumetrics_render_time.average());
		}

		TIMING("Tonemapping", m_tonemap_time.average());
		TIMING("Debug draw", m_debug_draw_time.average());
		// TIMING("PP blur", m_pp_blur_time.average());

		ImGui::EndTable();
	}

	ImGui::Begin("Settings");
	{
		ImGui::Text("T: %6.2f", _running_time.count());

		if (ImGui::CollapsingHeader("Camera Info", ImGuiTreeNodeFlags_DefaultOpen))
		{
			const auto cam_pos   = m_camera.position();
			const auto cam_fwd   = m_camera.forwardVector();
			const auto cam_right = m_camera.rightVector();
			const auto cam_up    = m_camera.upVector();
			const auto cam_speed = glm::length(_world.entities().get<component::Velocity>(m_camera.entity_id()).value);
			const auto pitchYaw  = m_camera.pitchYaw();
			ImGui::Text("     Yaw : %6.1f° Pitch : %5.1f   N/F : %3.1f/%4.0f°\n"
						"Position : %5.1f ; %5.1f ; %5.1f  Spd : %.1f\n"
						"Forward  : %5.2f ; %5.2f ; %5.2f\n"
						"Right    : %5.2f ; %5.2f ; %5.2f\n"
						"Up       : %5.2f ; %5.2f ; %5.2f",
						glm::degrees(pitchYaw.second), glm::degrees(pitchYaw.first),
						m_camera.nearPlane(), m_camera.farPlane(),
						cam_pos.x, cam_pos.y, cam_pos.z, cam_speed,
						cam_fwd.x, cam_fwd.y, cam_fwd.z,
						cam_right.x, cam_right.y, cam_right.z,
						cam_up.x, cam_up.y, cam_up.z);
			ImGui::Text("PVS size : %lu", _cameraPvs.size());
			ImGui::Text("Lights PVS size : %lu", _lightsPvs.size());

			ImGui::Checkbox("Draw AABB", &m_debug_draw_aabb);

			m_camera_fov = m_camera.verticalFov();  // show the active camera's actual value
			if(ImGui::SliderFloat("FOV", &m_camera_fov, 25.f, 150.f))
			{
				// render() regenerates the shading cluster grid when the projection changes
				const auto active_camera = std::dynamic_pointer_cast<RGL::system::CameraSystem>(_world.get("camera"))->active();
				_world.entities().patch<component::CameraPerspective>(active_camera, [this](auto &perspective) {
					perspective.vertical_fov = glm::radians(m_camera_fov);
				});
			}
			static float target_fps = static_cast<float>(1.0 / m_frame_time);
			if(ImGui::SliderFloat("Target FPS", &target_fps, 5.f, 200.f))
				m_frame_time = 1.f / target_fps;
		}

		if(ImGui::CollapsingHeader("Lighting"))//, ImGuiTreeNodeFlags_DefaultOpen))
		{
			ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.5f); // less wide sliders

			ImGui::ColorEdit3("Ambient", glm::value_ptr(_ambient_radiance));
			if(ImGui::BeginCombo("IBL", m_hdr_maps_names[m_current_hdr_map_idx].data()))
			{
				for (uint8_t idx = 0; idx < std::size(m_hdr_maps_names); ++idx)
				{
					const bool is_selected = (m_current_hdr_map_idx == idx);
					if (ImGui::Selectable(m_hdr_maps_names[idx].data(), is_selected))
					{
						m_current_hdr_map_idx = idx;
						PrecomputeIndirectLight(FileSystem::getResourcesPath() / "textures" / "skyboxes" / "IBL" / m_hdr_maps_names[m_current_hdr_map_idx]);
					}

					if (is_selected)
						ImGui::SetItemDefaultFocus();
				}
				ImGui::EndCombo();
			}
			ImGui::SliderFloat("IBL strength", &_ibl_strength, 0.f, 2.f, "%.2f");
			ImGui::SliderFloat("IBL specular", &_ibl_specular_strength, 0.f, 2.f, "%.2f");
			ImGui::SliderFloat("IBL MIP level", &_ibl_mip_level, 0.0, glm::log2(float(m_env_cubemap_rt->width())), "%.1f");

			static float falloff_power { _light_mgr.falloff_power() };
			if(ImGui::SliderFloat("Falloff power", &falloff_power, 10.f, 1000.f, "%.0f"))
				_light_mgr.set_falloff_power(falloff_power);
			static float spec_distance { m_camera.farPlane()*0.1f };
			if(ImGui::SliderFloat("Specular distance", &spec_distance, .5f, 100.f, "%.1f"))
				m_clustered_pbr_shader->setUniform("u_specular_max_distance"sv, spec_distance);
			if(auto sun_id = _light_mgr.sun_id(); sun_id != NO_LIGHT_ID)
				ImGui::SliderFloat("Sun size", &_sun_size, 0.1f, 5.f, "%.1f");
			ImGui::Text("Cluster  resolution: %u x %u x %u", m_cluster_resolution.x, m_cluster_resolution.y, m_cluster_resolution.z);
			ImGui::Checkbox("Draw cluster grid (slow!)  [c]", &m_debug_draw_cluster_grid);
			if(ImGui::Checkbox("Show cluster geom", &m_debug_cluster_geom) and m_debug_cluster_geom)
			{
				m_debug_clusters_occupancy = false;
				m_debug_tile_occupancy = false;
			}
			if(ImGui::Checkbox("Show cluster occupancy", &m_debug_clusters_occupancy) and m_debug_clusters_occupancy)
			{
				m_debug_cluster_geom = false;
				m_debug_tile_occupancy = false;
			}
			if(ImGui::Checkbox("Show tile occupancy", &m_debug_tile_occupancy) and m_debug_tile_occupancy)
			{
				m_debug_cluster_geom = false;
				m_debug_clusters_occupancy = false;
			}
			static bool show_unshaded { false };
			if(ImGui::Checkbox("Show unshaded as red", &show_unshaded))
				m_clustered_pbr_shader->setUniform("u_debug_unshaded_clusters"sv, show_unshaded);

			if (m_debug_cluster_geom or m_debug_clusters_occupancy or m_debug_draw_cluster_grid or m_debug_tile_occupancy)
				ImGui::SliderFloat("Debug overlay blend", &m_debug_coverlay_blend, 0.0f, 1.0f);

			ImGui::Checkbox("Draw light icons", &m_debug_draw_light_markers);
			ImGui::Checkbox("Draw surface light geometry", &m_draw_surface_lights_geometry);

			ImGui::PopItemWidth();
		}

		static std::string ao_label = "Ambient Occlusion (GTAO)  o:";
		static const auto ao_label_size = 28u;
		if(m_gtao_pp.enabled() and ao_label.size() != ao_label_size + 5)
		{
			ao_label.resize(ao_label_size);
			ao_label.append(" [ON]");
		}
		else if(not m_gtao_pp.enabled() and ao_label.size() != ao_label_size + 6)
		{
			ao_label.resize(ao_label_size);
			ao_label.append(" [off]");
		}
		if (ImGui::CollapsingHeader(ao_label.c_str()))
		{
			bool b = m_gtao_pp.enabled();
			if(ImGui::Checkbox("Enabled", &b))
				m_gtao_pp.setEnabled(b);

			if(ImGui::BeginCombo("Quality", PP::qualityName(m_gtao_pp.quality()).data()))
			{
				for(const auto &q: { PP::Quality::Terrible, PP::Quality::Low, PP::Quality::Medium, PP::Quality::High, PP::Quality::Super, PP::Quality::Insane })
				{
					const auto is_selected = q == m_gtao_pp.quality();
					if (ImGui::Selectable(PP::qualityName(q).data(), is_selected))
						m_gtao_pp.setQuality(q);
					if(is_selected)
						ImGui::SetItemDefaultFocus();
				}
				ImGui::EndCombo();
			}
			ImGui::SliderFloat("Strength", &_ambient_occlusion_scale, 0.f, 2.f, "%.2f");

			// TODO: add parameters
			{
				float v;
				int i;
				// #define AO_PARAM(_label_, _getter_, _setter_, _min_, _max_) \
				// 			v = m_gtao_pp. # _getter_ (); \
				// 			if(ImGui::SliderFloat(_label_, &v, _min_, _max_, "%.2f")) \
				// 				m_gtao_pp. # _setter_ (v);

				// 			AO_PARAM("Effect radius", radius, setRadius, 0.01f, 5.f);
				v = m_gtao_pp.radius();
				if(ImGui::SliderFloat("Effect radius", &v, 0.01f, 5.f, "%.2f"))
					m_gtao_pp.setRadius(v);
				v = m_gtao_pp.falloff();
				if(ImGui::SliderFloat("Falloff", &v, 0.01f, 5.f, "%.2f"))
					m_gtao_pp.setFalloff(v);
				v = m_gtao_pp.radiusMul();
				if(ImGui::SliderFloat("Radius Multiplier", &v, 0.1f, 2.f, "%.2f"))
					m_gtao_pp.setRadiusMul(v);
				v = m_gtao_pp.finalValuePower();
				if(ImGui::SliderFloat("Final power", &v, 0.1f, 5.f, "%.2f"))
					m_gtao_pp.setFinalValuePower(v);
				i = int(m_gtao_pp.denoisePassCount());
				if(ImGui::SliderInt("Denoise passes", &i, 1, 5))
					m_gtao_pp.setDenoisePassCount(uint32_t(i));
				v = m_gtao_pp.denoiseBlurBeta();
				if(ImGui::SliderFloat("Denoise beta", &v, 0.1f, 2.f, "%.2f"))
					m_gtao_pp.setDenoiseBlurBeta(v);
				v = m_gtao_pp.sampleDistPower();
				if(ImGui::SliderFloat("Sample dist.", &v, 0.1f, 5.f, "%.2f"))
					m_gtao_pp.setSampleDistPower(v);
				v = m_gtao_pp.thinOccluderComp();
				if(ImGui::SliderFloat("Thin occluder", &v, 0.f, 2.f, "%.2f"))
					m_gtao_pp.setThinOccluderComp(v);
				v = m_gtao_pp.depthMipSampleOffset();
				if(ImGui::SliderFloat("Mip sample offset", &v, 0.5f, 5.f, "%.2f"))
					m_gtao_pp.setDepthMipSampleOffset(v);
			}
		}

		if (ImGui::CollapsingHeader("Tonemapper"))
		{
			ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);

			auto auto_exposure = m_tmo_pp.automaticExposureEnabled();
			if(ImGui::Checkbox("Automatic exposure", &auto_exposure))
				m_tmo_pp.setAutomaticExposureEnabled(auto_exposure);
			if(auto_exposure)
			{
				// float brighrness = m_camera.brightness();
				// if(ImGui::SliderFloat("Lightocity",        &brighrness,             -5.f, 5.f, "%.1f"))
				// 	m_camera.setBrightness(brighrness);
				auto lumaRange = m_tmo_pp.lumaRange();
				if(ImGui::SliderFloat("Luma range (dark)", &lumaRange.x,            -20.f, 5.f))
				{
					if(lumaRange.x > lumaRange.y)
						lumaRange.y = lumaRange.x + 0.1f;
					m_tmo_pp.setLumaRange(lumaRange.x, lumaRange.y);
				}
				if(ImGui::SliderFloat("Luma range (bright)", &lumaRange.y,          0.f, 20.f))
				{
					if(lumaRange.y < lumaRange.x)
						lumaRange.x = lumaRange.y - 0.1f;
					m_tmo_pp.setLumaRange(lumaRange.x, lumaRange.y);
				}
			}
			else
			{
				auto exposure = m_tmo_pp.manualExposure();
				if(ImGui::SliderFloat("Exposre", &exposure, 0, 50.f, "%.1f"))
					m_tmo_pp.setManualExposure(exposure);
			}
			ImGui::SliderFloat("Gamma",                &m_gamma,                0.f, 10.f, "%.1f");
			float saturation { 1.f };
			if(ImGui::SliderFloat("Saturation",        &saturation,             0.f, 5.0f, "%.1f"))
				m_tmo_pp.setSaturation(saturation);
			ImGui::PopItemWidth();
		}

		static std::string bloom_label = "Bloom  b:";
		static const auto bloom_label_size = 9u;
		if(m_bloom_pp.enabled()and bloom_label.size() != bloom_label_size + 5)
		{
			bloom_label.resize(bloom_label_size);
			bloom_label.append(" [ON]");
		}
		else if(not m_bloom_pp.enabled() and bloom_label.size() != bloom_label_size + 6)
		{
			bloom_label.resize(bloom_label_size);
			bloom_label.append(" [off]");
		}
		if (ImGui::CollapsingHeader(bloom_label.c_str()))
		{
			bool enabled = m_bloom_pp.enabled();
			if(ImGui::Checkbox("Enabled (b)", &enabled))
				m_bloom_pp.setEnabled(enabled);
			if(enabled)
			{
				auto threshold = m_bloom_pp.threshold();
				if(ImGui::SliderFloat("Threshold",      &threshold,      0, 15.f, "%.1f"))
					m_bloom_pp.setThreshold(threshold);
				auto knee = m_bloom_pp.knee();
				if(ImGui::SliderFloat("Knee",           &knee,           0,  1.f, "%.1f"))
					m_bloom_pp.setKnee(knee);
				auto intensity = m_bloom_pp.intensity();
				if(ImGui::SliderFloat("Intensity",      &intensity,      0,  2.f, "%.1f"))
					m_bloom_pp.setIntensity(intensity);
				auto dirt_intensity = m_bloom_pp.dirtIntensity();
				if(ImGui::SliderFloat("Dirt intensity", &dirt_intensity, 0, 10.f, "%.1f"))
					m_bloom_pp.setDirtIntensity(dirt_intensity);
			}
		}

		static std::string fog_label = "Fog / Volumetrics  f:";
		static const auto fog_label_size = 21u;
		if(m_volumetrics_pp.enabled() and fog_label.size() != fog_label_size + 5)
		{
			fog_label.resize(fog_label_size);
			fog_label.append(" [ON]");
		}
		else if(not m_volumetrics_pp.enabled() and fog_label.size() != fog_label_size + 6)
		{
			fog_label.resize(fog_label_size);
			fog_label.append(" [off]");
		}
		if(ImGui::CollapsingHeader(fog_label.c_str()))//, ImGuiTreeNodeFlags_DefaultOpen))
		{
			auto enabled = m_volumetrics_pp.enabled();
			if(ImGui::Checkbox("Enabled (f)",    &enabled))
				m_volumetrics_pp.setEnabled(enabled);
			if(enabled)
			{
				auto fog_strength = m_volumetrics_pp.strength();
				if(ImGui::SliderFloat("Strength", &fog_strength, 0.f, 4.f))
					m_volumetrics_pp.setStrength(fog_strength);
				auto fog_density = m_volumetrics_pp.density();
				if(ImGui::SliderFloat("Density", &fog_density, 0.f, 1.f))
					m_volumetrics_pp.setDensity(fog_density);
				static float anisotropy { 0.7f };
				if(ImGui::SliderFloat("Anisotropy", &anisotropy, -1.f, 1.f))
					m_volumetrics_pp.setAnisotropy(anisotropy);
				static bool fog_noise { false };
				if(ImGui::Checkbox("Fog noise", &fog_noise))
					m_volumetrics_pp.setNoiseEnabled(fog_noise);
				if(fog_noise)
				{
					static glm::vec3 noise_offset(0);
					if(ImGui::SliderFloat("Noise offset X", &noise_offset.x, 0.f, 100.f))
						m_volumetrics_pp.setNoiseOffset(noise_offset);
					if(ImGui::SliderFloat("Noise offset Y", &noise_offset.y, 0.f, 100.f))
						m_volumetrics_pp.setNoiseOffset(noise_offset);
					if(ImGui::SliderFloat("Noise offset Z", &noise_offset.z, 0.f, 100.f))
						m_volumetrics_pp.setNoiseOffset(noise_offset);
					static glm::vec3 noise_freq{ 0.2f };
					if(ImGui::SliderFloat("Noise frequency X", &noise_freq.x, 0.f, 5.f))
						m_volumetrics_pp.setNoiseFrequency(noise_freq);
					if(ImGui::SliderFloat("Noise frequency Y", &noise_freq.y, 0.f, 5.f))
						m_volumetrics_pp.setNoiseFrequency(noise_freq);
					if(ImGui::SliderFloat("Noise frequency Z", &noise_freq.z, 0.f, 5.f))
						m_volumetrics_pp.setNoiseFrequency(noise_freq);
				}
				static bool z_noise_enabled { true };
				if(ImGui::Checkbox("Z-Noise", &z_noise_enabled))
					m_volumetrics_pp.setFroxelNoiseEnabled(z_noise_enabled);
				static bool blend_enabled { true };
				if(ImGui::Checkbox("Temporal blending", &blend_enabled))
					m_volumetrics_pp.setTemporalBlending(blend_enabled);
				if(blend_enabled)
				{
					auto fog_blend_weight = m_volumetrics_pp.temporalBlendWeight();
					if(ImGui::SliderFloat("Temporal blend", &fog_blend_weight, 0.f, 0.99f, "%.2f"))  // lerp: <current> - <previous
						m_volumetrics_pp.setTemporalBlendWeight(fog_blend_weight);
				}
				float shadow_bias = m_volumetrics_pp.shadowBias();
				if(ImGui::SliderFloat("Shadow bias", &shadow_bias, -0.01f, 0.05f, "%.4f"))
					m_volumetrics_pp.setShadowBias(shadow_bias);
				auto z_backoff = m_volumetrics_pp.froxelZBackoff();
				if(ImGui::SliderFloat("Z backoff", &z_backoff, 0.f, 4.f, "%.1f"))
					m_volumetrics_pp.setFroxelZBackoff(z_backoff);
				static bool blur3_enabled { true };
				if(ImGui::Checkbox("3D Blur", &blur3_enabled))
					m_volumetrics_pp.setFroxelBlurEnabled(blur3_enabled);
				static bool blur2_enabled { false };
				if(ImGui::Checkbox("2D Blur", &blur2_enabled))
					m_volumetrics_pp.setPostBlurEnabled(blur2_enabled);
			}
		}

		if(ImGui::CollapsingHeader("Shadows", ImGuiTreeNodeFlags_DefaultOpen))
		{
			auto backoff = _shadow_atlas.csm_backoff();
			if(ImGui::SliderFloat("CSM backoff distance", &backoff, 1.f, 100.f, "%.1f"))
				_shadow_atlas.set_csm_backoff(backoff);
			ImGui::SliderFloat("Shadow occlusion",   &m_shadow_occlusion,             .05f,  1.f,    "%.2f");
			ImGui::SliderFloat("Bias constant",      &_shadow_bias_constant,        -.001f,  .001f, "%.6f");
			if(ImGui::RadioButton("Cull front faces", _shadow_cull_face_front == true))
				_shadow_cull_face_front = true;
			ImGui::SameLine();
			if(ImGui::RadioButton("Cull back faces",  _shadow_cull_face_front == false))
				_shadow_cull_face_front = false;
			auto &polygon_offset = _shadow_cull_face_front? _polygon_offset_cull_front: _polygon_offset_cull_back;
			ImGui::SliderFloat("Polygon offset",     &polygon_offset[0],            -5.f,    5.f,    "%.4f");
			// with a float depth buffer, one unit is ~6e-8 (for depths in [0.5, 1)), hence the large range
			ImGui::SliderFloat("        unit",       &polygon_offset[1],            -5000.f, 5000.f, "%.0f", ImGuiSliderFlags_Logarithmic);
			auto &normal_offset = _shadow_cull_face_front? _shadow_normal_offset_cull_front: _shadow_normal_offset_cull_back;
			ImGui::SliderFloat("Normal offset",      &normal_offset,                 0.f,    4.f,    "%.2f texels");

			static auto stabilize = _shadow_atlas.csm_stabilization();
			if(ImGui::Checkbox("Stabilize light view", &stabilize))
				_shadow_atlas.set_csm_stabilization(stabilize);
			ImGui::Checkbox("Colorize shadow slots", &_debug_colorize_shadows);
			ImGui::Checkbox("Contact shadows", &_shadow_contacts);
			if(_shadow_contacts)
			{
				ImGui::SliderFloat("Max ray length", &_shadow_contact_max_ray_length, 0.001f, 0.5f, "%.3f");
				ImGui::SliderFloat("Max depth diff", &_shadow_contact_max_zdiff, 0.0005f, 0.01f, "%.5f");
				ImGui::Checkbox("Colorize contact shadows", &_debug_colorize_contact_shadows);
			}

			static std::string size_line(64, ' ');
			size_line.clear();
			for(const auto &[size, count]: _shadow_atlas.allocated_counts())
				size_line += std::format("  {:4}: {}", size, count);
			if(size_line.empty())
				ImGui::Text("  -- no shadow maps");
			else
				ImGui::Text("  %s", size_line.c_str());

			ImGui::Text("Rendered:  Lights: %3lu  Slots: %lu", _shadow_maps_rendered, _shadow_map_atlas_slots_rendered);
		}

		if(ImGui::CollapsingHeader("Textures", ImGuiTreeNodeFlags_DefaultOpen))
		{
			static const char *rt_names[] = {
				"-- No selection",
				// cube
				"env_cubemap_rt  [cube]",
				"irradiance_cubemap_rt  [cube]",
				"prefiltered_env_map_rt  [cube]",

				// 2d
				"depth_pass_rt",   // 4
				"rt",
				"pp_low_rt",
				"pp_full_rt",
				"final_rt",
				"shadow_atlas",
				"luma_filter",

				"AO: lin-depth", // 11
				"AO: filter depth",
				"AO: noisy:0",
				"AO: noisy:1",
				"AO: result",

				// 3d
				"volumetric froxels [3d]",  // 16
				"volumetric froxels back [3d]",
				"volumetric froxels acc [3d]",
			};
			static int current_image = 9;
			ImGui::Combo("Render target", &current_image, rt_names, std::size(rt_names));

			RenderTarget::Texture2d *rt = nullptr;
			RenderTarget::Cube *rtc = nullptr;
			const Texture2D *t2 = nullptr;
			const Texture3D *t3 = nullptr;

			switch(current_image)
			{
			// cube
			case  1: rtc = m_env_cubemap_rt.get(); break;
			case  2: rtc = m_irradiance_cubemap_rt.get(); break;
			case  3: rtc = m_prefiltered_env_map_rt.get(); break;
			case  4: rt = &m_depth_pass_rt; break;
			case  5: rt = &_rt; break;
			case  6: rt = &_pp_low_rt; break;
			case  7: rt = &_pp_full_rt; break;
			case  8: rt = &_final_rt; break;
			case  9: rt = &_shadow_atlas; break;
			case 10: rt = RGL::RenderTarget::get("luma_filter"); break;
			// 2d
			case 11: t2 = &m_gtao_pp.linearDepthTexture(); break;
			case 12: t2 = &m_gtao_pp.filteredDepthTexture(); break;
			case 13: t2 = &m_gtao_pp.noisyTexture(0); break;
			case 14: t2 = &m_gtao_pp.noisyTexture(1); break;
			case 15: t2 = &_pp_ao_result; break;
			// 3d
			case 16: t3 = &m_volumetrics_pp.froxel_texture(0); break;
			case 17: t3 = &m_volumetrics_pp.froxel_texture(1); break;
			case 18: t3 = &m_volumetrics_pp.froxel_texture(2); break;
			}
			assert(rt != nullptr or t2 != nullptr or t3 != nullptr);
			// const bool is_cube = current_image >= 1 and current_image <= 3;
			// const bool is_depth = current_image == 4;

			static ImVec2 default_top_left { 0, 1 };
			static ImVec2 default_bottom_right { 1, 0 };

			static ImVec2 top_left = default_top_left;
			static ImVec2 bottom_right = default_bottom_right;

			const auto vMin = ImGui::GetWindowContentRegionMin();
			const auto vMax = ImGui::GetWindowContentRegionMax();
			const auto win_width = std::min(vMax.x - vMin.x, 512.f);
			static std::string meta_info;
			meta_info.clear();

			if(t3)
			{
				const auto &meta = t3->GetMetadata();
				const float aspect = float(meta.width) / float(meta.height);

				const ImVec2 img_size { win_width, float(win_width)/aspect };

				static RenderTarget::Texture2d tex3d_rt;
				if(not tex3d_rt)
					tex3d_rt.create("tex3d-preview", 512, 512, RenderTarget::Color::Texture, RenderTarget::Depth::None);

				static int major_axis { 2 };
				ImGui::Combo("Major axis", &major_axis, "X\0Y\0Z\0");
				static float level { 0 };
				const char *axis_names[] = { "X", "Y", "Z" };
				ImGui::SliderFloat(axis_names[major_axis], &level, 0, 1, "%.2f");

				static float brightness { 4 };
				ImGui::SliderFloat("Brightness", &brightness, 0, 10, "%.1f");

				static float alpha_boost { 5 };
				ImGui::SliderFloat("Alpha boost", &alpha_boost, 1, 10, "%.1f");

				const auto shader_path = FileSystem::getResourcesPath() / "shaders";
				static Shader shader(shader_path / "imgui_3d_texture.vert", shader_path / "imgui_3d_texture.frag");
				if(not shader)
					shader.link();

				// shader.setUniform("u_projection"sv, glm::mat4(1));
				shader.setUniform("u_axis", major_axis);
				shader.setUniform("u_level", level);
				shader.setUniform("u_brightness"sv, brightness);
				shader.setUniform("u_alpha_boost"sv, alpha_boost);

				visualize_3d_texture(*t3, tex3d_rt, shader);

				rt = &tex3d_rt;
				const auto color_f = meta.channel_format;
				std::format_to(std::back_inserter(meta_info), "Color: {} x {} x {}  {}", meta.width, meta.height, meta.depth, gl_lookup::enum_name(color_f).substr(3));
			}

			if(rt)
			{
				float aspect = float(rt->width()) / float(rt->height());

				if(rt == &_shadow_atlas)
				{
					glm::vec2 atlas_size { rt->width(), rt->height() };
					static std::string selected_label = "< whole atlas >";
					selected_label.reserve(32);
					static LightID selected_light { NO_LIGHT_ID };
					static uint32_t selected_slot { std::numeric_limits<uint32_t>::max() };
					static std::string label;
					label.reserve(32);
					if(ImGui::BeginCombo("Atlas light", selected_label.c_str()))
					{
						label = "< whole atlas >";
						if(ImGui::Selectable(label.c_str(), selected_label == label))
						{
							selected_label = label;
							top_left = default_top_left;
							bottom_right = default_bottom_right;
							// Log::debug("  no region");
						}

						for(const auto &[light_id, atlas_light]: _shadow_atlas.allocated_lights())
						{
							auto is_selected = selected_light == light_id;
							label.clear();

							const auto light_ent = entt::entity(light_id);
							const auto &general = _world.entities().get<component::LightGeneral>(light_ent);
							std::format_to(std::back_inserter(label), "{{{}}} {}: {} slots", light_id, _light_mgr.type_name(general.light_type), atlas_light.num_slots);
							if(light_id == _pov_light_id)
								label.append(" pov");
							ImGui::Selectable(label.c_str(), is_selected, ImGuiSelectableFlags_Disabled);

							static const char *face_names[] = { " left", " right", " up", " down", " forw.", " backw." };

							for(auto slot = 0u; slot < atlas_light.num_slots; ++slot)
							{
								// ImGui::PushID(123);
								auto is_slot_selected = is_selected and slot == selected_slot;
								label.clear();

								if(uint(atlas_light.slot_config) == 3u) // i.e. SlotConfig::Cascaded (we're not including shadow_atlas.h)
									std::format_to(std::back_inserter(label), "  {}: cascade {} ({})", light_id, slot, atlas_light.slots[slot].size);
								else
									std::format_to(std::back_inserter(label), "  {}: slot {} ({})", light_id, slot, atlas_light.slots[slot].size);
								if(general.light_type == LightType::Point)
									label.append(face_names[slot]);

								if(ImGui::Selectable(label.c_str(), is_slot_selected))
								{
									selected_light = light_id;
									selected_slot = slot;
									selected_label = label;
									// std::format_to(std::back_inserter(selected_label), "{}, slot {} ({})", light_id, slot, atlas_light.slots[slot].size);

									const auto rect = glm::vec4(atlas_light.slots[slot].rect);
									top_left = ImVec2{ rect.x / atlas_size.x, rect.y / atlas_size.y };
									bottom_right = ImVec2{ (rect.x + rect.z) / atlas_size.x, (rect.y + rect.w) / atlas_size.y };
									// Log::debug("  region {:.2f}; {:.2f}  {:.2f}x{:.2f}", top_left.x, top_left.y, bottom_right.x, bottom_right.y);
								}
								if(is_selected)
									ImGui::SetItemDefaultFocus();
							}
						}
						ImGui::EndCombo();
					}
				}
				else
				{
					top_left = default_top_left;
					bottom_right = default_bottom_right;
					// Log::debug("  no region");
				}

				const ImVec2 img_size { win_width, float(win_width)/aspect };

				if(rt->has_color() and rt->color_texture())
				{
					const auto &texture = rt->color_texture();

					// TODO: use custom shader to enable brightness and alpha boost controls

					ImGui_ImageEx(texture.texture_id(), img_size, top_left, bottom_right, 0);

					if(not meta_info.empty())
						ImGui::Text("%s", meta_info.c_str());
					else
					{
						const auto color_f = rt->color_format();
						ImGui::Text("Color: %u x %u  %s", rt->width(), rt->height(), gl_lookup::enum_name(color_f).substr(3).data());
					}
				}

				if(rt->has_depth() and rt->depth_texture())
				{
					const auto &texture = rt->depth_texture();

					static float depth_brightness { 1.f };
					if(ImGui::SliderFloat("Brightness", &depth_brightness, 1, 100, "%.1f"))
						m_imgui_depth_texture_shader->setUniform("u_brightness"sv, depth_brightness);
					// render with shader to show as gray scale
					ImGui_ImageEx(texture.texture_id(), img_size, top_left, bottom_right, m_imgui_depth_texture_shader->program_id());

					const auto depth_f = rt->depth_format();
					ImGui::Text("Depth: %u x %u  %s", rt->width(), rt->height(), gl_lookup::enum_name(depth_f).substr(3).data());
				}
			}

			if(t2)
			{
				const auto &meta = t2->GetMetadata();
				const float aspect = float(meta.width) / float(meta.height);
				const ImVec2 img_size { win_width, float(win_width)/aspect };
				ImGui_ImageEx(t2->texture_id(), img_size, top_left, bottom_right, 0);

				std::format_to(std::back_inserter(meta_info), "Color: {} x {}", meta.width, meta.height);//, gl_lookup::enum_name(color_f).substr(3));
				ImGui::Text("%s", meta_info.c_str());
			}

			if(rtc)
			{
				float aspect = float(rtc->width()) / float(rtc->height());

				const ImVec2 img_size { win_width / 2, float(win_width / 2)/aspect };

				if(rtc->has_color() and rtc->color_texture())
				{
					const auto &texture = rtc->color_texture();

					const char *names[] = { "right", "left", "up", "down", "front", "back" };
					for(auto face = 0u; face < 6; ++face)
					{
						ImGui_ImageEx(texture.texture_face_id(CubeFace(face)), img_size, top_left, bottom_right, 0);
						ImGui::Text("%u: %s", face, names[face]);
					}
				}
			}
		}
	}
	ImGui::End();

	ImGui::Begin("Lights");
	{
		if(ImGui::Button("Load...", { 120, 0 }))
		{
			Log::info("TODO: Load lights from file");
			// _light_mgr.clear();
			// _light_mgr.create_from(fp);
		}
		ImGui::SameLine();
		if(ImGui::Button("Save...", { 120, 0 }))
		{
			Log::info("TODO: Save lights to file");
			// _light_mgr.write_to(fp);
		}


		if(ImGui::Button("+ point"))
		{
			[[maybe_unused]] auto lid = _light_mgr.add(PointLightParams{
				.color = { 1, 1, 1 },
				.intensity = 25.f,
				.fog = 1.f,
				.shadow_caster = true,
				.contact_shadows = true,
				.position = m_camera.position(),
			});
		}
		ImGui::SameLine();
		if(ImGui::Button("+ spot"))
		{
			[[maybe_unused]] auto lid = _light_mgr.add(SpotLightParams{
				.color = { 1, 1, 1 },
				.intensity = 25.f,
				.fog = 1.f,
				.shadow_caster = true,
				.contact_shadows = true,
				.position = m_camera.position(),
				.direction = m_camera.forwardVector(),
				.outer_angle = glm::radians(m_camera.verticalFov() - 10) / 2,
				.inner_angle = glm::radians(m_camera.verticalFov() - 10) / 3,
			});
		}

		static std::string selected_light_label = "< select light >";
		static auto selected_light_id { NO_LIGHT_ID };

		if(ImGui::BeginCombo("Edit", selected_light_label.c_str()))
		{
			for(auto idx = 0u; idx < _light_mgr.size(); ++idx)
			{
				const auto light_id = _light_mgr.light_id(idx);
				const auto light_ent = entt::entity(light_id);
				const auto &general = _world.entities().get<component::LightGeneral>(light_ent);

				static std::string label;
				label.reserve(32);
				label.clear();
				std::format_to(std::back_inserter(label), "{{{}}} {}", light_id, _light_mgr.type_name(general.light_type));
				if(light_id == _pov_light_id)
					label.append(" POV");
				const auto is_selected = selected_light_id == light_id;
				if(ImGui::Selectable(label.c_str(), is_selected))
				{
					selected_light_id = light_id;
					selected_light_label = label;
					Log::debug("{{{}}} editing light properties", selected_light_id);
				}

				if(is_selected)
					ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}

		if(selected_light_id != NO_LIGHT_ID)
		{
			auto general = _world.entities().get<component::LightGeneral>(entt::entity(selected_light_id));

			if(ImGui::Checkbox("Enabled", &general.enabled))
			{
				Log::debug("enable {}", general.enabled);
				_light_mgr.set_enabled(selected_light_id, general.enabled);
			}
			ImGui::SameLine();
			ImGui::PushStyleColor(ImGuiCol_Button, { 0.7f, 0.2f, 0.1f, 1.f });
			ImGui::Button("  Delete  ");
			ImGui::PopStyleColor();


			static bool edit { false };
			if(ImGui::Checkbox("Mvve / rotate", &edit))
			{
				Log::debug("edit: {}", edit);
				// TODO
			}

			if(ImGui::ColorEdit3("Color", glm::value_ptr(general.color)))
				_light_mgr.set_color(selected_light_id, general.color);
			if(ImGui::SliderFloat("Intensity", &general.intensity, 1, 1000, "%.0f"))
				_light_mgr.set_intensity(selected_light_id, general.intensity);
			if(general.light_type == LightType::Directional)
			{
				auto transform = _world.entities().get<component::Transform>(entt::entity(selected_light_id));
				auto direction = transform.direction();
				float elevation = glm::degrees(-std::asin(direction.y));
				float azimuth   = glm::degrees(std::atan2(direction.x, direction.z));

				auto changed =  ImGui::SliderFloat("Azimuth",   &azimuth,    -180.f, 180.f, "%.1f");
					 changed |= ImGui::SliderFloat("Elevation", &elevation,  -15.f,  89.9f, "%.1f");

				if(changed)
				{
					elevation = glm::radians(-elevation);
					azimuth   = glm::radians(azimuth);
					direction = {
						std::sin(azimuth) * std::cos(elevation),
						std::sin(elevation),
						std::cos(azimuth) * std::cos(elevation),
					};
					_light_mgr.set_direction(selected_light_id, direction);
				}
			}
			if(general.light_type == LightType::Spot)
			{
				const auto &spot = _world.entities().get<component::SpotLight>(entt::entity(selected_light_id));
				float outer_angle = glm::degrees(spot.outer_angle);
				float inner_angle = glm::degrees(spot.inner_angle);
				float angle_ratio = inner_angle * 100.f / outer_angle;
				if(ImGui::SliderFloat("Angle", &outer_angle, 0.1f, 89.9f, "%.1f"))
				{
					_light_mgr.set_spot_angle(selected_light_id, glm::radians(outer_angle), glm::radians((angle_ratio / 100.f) * outer_angle));
				}
				// specify inner angle as a percentage of the outer angle
				if(ImGui::SliderFloat("Inner angle", &angle_ratio, 0, 100, "%.1f%%"))
					_light_mgr.set_spot_angle(selected_light_id, glm::radians(outer_angle), glm::radians((angle_ratio / 100.f) * outer_angle));
			}

			auto cast_shadows = general.shadow_caster;
			if(ImGui::Checkbox("Cast shadow", &cast_shadows))
			{
				_light_mgr.modify_flags(selected_light_id,
										cast_shadows? LIGHT_SHADOW_CASTER: 0,
										not cast_shadows? LIGHT_SHADOW_CASTER: 0);
			}

			if(cast_shadows)
			{
				auto contact_shadows = general.contact_shadows;
				if(ImGui::Checkbox("Contact shadows", &contact_shadows))
				{
					_light_mgr.modify_flags(selected_light_id,
											contact_shadows? LIGHT_CONTACT_SHADOWS: 0,
											not contact_shadows? LIGHT_CONTACT_SHADOWS: 0);
				}
			}

			auto is_volumetric = general.is_volumetric;
			if(ImGui::Checkbox("Volumetric", &is_volumetric))
			{
				_light_mgr.modify_flags(selected_light_id,
										is_volumetric?LIGHT_VOLUMETRIC: 0,
										not is_volumetric?LIGHT_VOLUMETRIC: 0);
			}

			if(selected_light_id == _pov_light_id)
				ImGui::SliderFloat("Distance", &_pov_light_distance, -5.f, 5.f, "%.1f");

			// more properties...
		}
	}
	ImGui::End();

}

void ImGui_ImageEx(ImTextureID texture_id, ImVec2 size, ImVec2 uv0, ImVec2 uv1, GLuint shader_id)
{
	struct CB_args
	{
		GLuint program_id;
		GLuint texture_id;
	};

	auto *args = new CB_args{
		.program_id = shader_id,
		.texture_id = GLuint(texture_id),
	};

	static TextureSampler clamp0_sampler;
	if(not clamp0_sampler)
	{
		clamp0_sampler.Create();
		clamp0_sampler.SetFiltering(TextureFiltering::Minify, TextureFilteringParam::Linear);
		clamp0_sampler.SetFiltering(TextureFiltering::Magnify, TextureFilteringParam::Linear);
	}

	auto dl = ImGui::GetWindowDrawList();

	dl->AddCallback([](const ImDrawList *, const ImDrawCmd *cmd) {
		CB_args *args = static_cast<CB_args *>(cmd->UserCallbackData);
		if(args->program_id)
		{
			const auto *draw_data = ImGui::GetDrawData();
			float left = draw_data->DisplayPos.x;
			float right = draw_data->DisplayPos.x + draw_data->DisplaySize.x;
			float top = draw_data->DisplayPos.y;
			float bottom = draw_data->DisplayPos.y + draw_data->DisplaySize.y;

			const auto ortho_proj = glm::orthoLH(left, right, bottom, top, 1.f, -1.f);

			glUseProgram(args->program_id);
			const auto projLoc = glGetUniformLocation(args->program_id, "u_projection");
			glUniformMatrix4fv(projLoc, 1, GL_FALSE, glm::value_ptr(ortho_proj));
		}
		glBindTextureUnit(0, args->texture_id);
		delete args;

		clamp0_sampler.Bind(0);
	}, args);

	dl->AddImage(texture_id, ImGui::GetCursorScreenPos(), ImGui::GetCursorScreenPos() + size, uv0, uv1);
	ImGui::Dummy(size);  // Reserve layout space *before* drawing

	dl->AddCallback([](const ImDrawList *, const ImDrawCmd *) {
		glUseProgram(0);
		glBindTextureUnit(0, 0);
		glBindSampler(0, 0);
	}, nullptr);

	// reset all ImGui state
	dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
}

void visualize_3d_texture(const Texture3D &t3, RenderTarget::Texture2d &out, Shader &shader)
{
	// TODO: visualize the 3d texture, somehow.
	//   render to 'out'

	GLint prev_fbo { 0 };
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prev_fbo);

	out.bindRenderTarget();

	static GLuint _empty { 0 };
	if(not _empty)
		glCreateVertexArrays(1, &_empty);

	t3.Bind(0);

	shader.bind();
	glBindVertexArray(_empty);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(prev_fbo));
}
