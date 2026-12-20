#include "static_model.h"

#include <glm/gtc/matrix_transform.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/component_wise.hpp>

#include <assimp/postprocess.h>

#include "shader.h"
#include "texture.h"  // IWYU pragma: keep
#include "instance_attributes.h"

#include <string_view>
using namespace std::literals;

namespace RGL
{

void StaticModel::BindVAO() const
{
	glBindVertexArray(m_vao_name);
}

void StaticModel::Render(const MaterialCSet &materials, uint32_t num_instances) const
{
	BindVAO();

	for(uint32_t idx = 0; idx < m_mesh_parts.size(); idx++)
	{
		if(materials.empty())
		{
			const auto material_index = m_mesh_parts[idx].m_material_index;
			applyMaterial(material_index, materials);
		}

		renderMeshPart(idx, num_instances);
	}

	glBindTextureUnit(0, 0); // why?
}

void StaticModel::RenderNoMaterial(uint32_t num_instances) const
{
	BindVAO();

	// TODO: for the alpha-test discard to work (in shadow_depth.frag),
	//   the albedo needs to be bound

	for(uint32_t idx = 0; idx < m_mesh_parts.size(); idx++)
		renderMeshPart(idx, num_instances);
}

// void StaticModel::Render(Shader& shader, uint32_t num_instances, const RGL::MaterialSet &materials) const
void StaticModel::Render(Shader& shader, const MaterialCSet &materials, uint32_t num_instances) const
{
	BindVAO();

	for(uint32_t idx = 0 ; idx < m_mesh_parts.size() ; idx++)
	{
		if(not materials.empty())
		{
			const auto material_index = m_mesh_parts[idx].m_material_index;
			applyMaterial(material_index, shader, materials);
		}

		renderMeshPart(idx, num_instances);
	}

	glBindTextureUnit(0, 0); // why?
}

void StaticModel::renderMeshPart(uint32_t part_idx, uint32_t num_instances) const
{
	const auto &mesh_part = m_mesh_parts[part_idx];

	if (num_instances == 0)
	{
		glDrawElementsBaseVertex(GLenum(m_draw_mode),
								 int(mesh_part.m_indices_count),
								 GL_UNSIGNED_INT,
								 (void*)(sizeof(unsigned int) * mesh_part.m_base_index),
								 int(mesh_part.m_base_vertex));
	}
	else
	{
		glDrawElementsInstancedBaseVertex(GLenum(m_draw_mode),
										  int(mesh_part.m_indices_count),
										  GL_UNSIGNED_INT,
										  (void*)(sizeof(unsigned int) * mesh_part.m_base_index),
										  GLsizei(num_instances),
										  int(mesh_part.m_base_vertex));
	}
}

void StaticModel::applyMaterial(uint_fast16_t material_index, const MaterialCSet &materials) const
{
	if (not materials.empty())
	{
		assert(material_index < materials.size());

		for(auto const& [texture_type, texture] : materials[material_index]->m_texture_map)
			texture->Bind(uint32_t(texture_type));
	}
}

void StaticModel::applyMaterial(uint_fast16_t material_index, Shader &shader, const MaterialCSet &materials) const
{
	applyMaterial(material_index, materials);

		   // Set uniforms based on the data in the material
	for (auto& [uniform_name, value] : materials[material_index]->m_bool_map)
		shader.setUniform(uniform_name, value);

	for (auto& [uniform_name, value] : materials[material_index]->m_float_map)
		shader.setUniform(uniform_name, value);

	for (auto& [uniform_name, value] : materials[material_index]->m_vec3_map)
		shader.setUniform(uniform_name, value);

}



void StaticModel::CalcTangentSpace(VertexData& vertex_data)
{
	vertex_data.tangents.resize(vertex_data.positions.size());
	std::fill(std::begin(vertex_data.tangents), std::end(vertex_data.tangents), glm::vec3(0.0f));

	for(unsigned idx = 0; idx < vertex_data.indices.size(); idx += 3)
	{
		auto i0 = vertex_data.indices[idx];
		auto i1 = vertex_data.indices[idx + 1];
		auto i2 = vertex_data.indices[idx + 2];

		auto edge1 = vertex_data.positions[i1] - vertex_data.positions[i0];
		auto edge2 = vertex_data.positions[i2] - vertex_data.positions[i0];

		auto delta_uv1 = vertex_data.texcoords[i1] - vertex_data.texcoords[i0];
		auto delta_uv2 = vertex_data.texcoords[i2] - vertex_data.texcoords[i0];

		float dividend = (delta_uv1.x * delta_uv2.y - delta_uv2.x * delta_uv1.y);
		float f = dividend == 0.0f ? 0.0f : 1.0f / dividend;

		glm::vec3 tangent(0.0f);
		tangent.x = f * (delta_uv2.y * edge1.x - delta_uv1.y * edge2.x);
		tangent.y = f * (delta_uv2.y * edge1.y - delta_uv1.y * edge2.y);
		tangent.z = f * (delta_uv2.y * edge1.z - delta_uv1.y * edge2.z);

		vertex_data.tangents[i0] += tangent;
		vertex_data.tangents[i1] += tangent;
		vertex_data.tangents[i2] += tangent;
	}

	for (unsigned idx = 0; idx < vertex_data.positions.size(); ++idx)
	{
		vertex_data.tangents[idx] = glm::normalize(vertex_data.tangents[idx]);
	}
}

void StaticModel::GenPrimitive(VertexData& vertex_data, bool generate_tangents)
{
	/* Release the previously loaded mesh if it was loaded. */
	if (m_vao_name)
	{
		Release();
	}

	if (generate_tangents)
	{
		CalcTangentSpace(vertex_data);
	}

	CreateBuffers(vertex_data);

	MeshPart mesh_part;
	mesh_part.m_base_index   = 0;
	mesh_part.m_base_vertex  = 0;
	mesh_part.m_indices_count = vertex_data.indices.size();

	m_mesh_parts.push_back(mesh_part);
}

void StaticModel::Release()
{
	glDeleteBuffers(1, &m_vbo_name);
	m_vbo_name = 0;

	glDeleteBuffers(1, &m_ibo_name);
	m_ibo_name = 0;

	glDeleteVertexArrays(1, &m_vao_name);
	m_vao_name = 0;

	m_draw_mode = DrawMode::TRIANGLES;

	m_mesh_parts.clear();
	// m_materials.clear();
}

void StaticModel::GenCone(float height, float radius, uint32_t slices, uint32_t stacks)
{
	VertexData vertex_data;

	float thetaInc = glm::two_pi<float>() / float(slices);
	float theta = 0.0f;

	/* Center bottom */
	glm::vec3 p = glm::vec3(0.0f, height, 0.0f);

	vertex_data.positions.push_back(-p);
	vertex_data.normals  .push_back(glm::vec3(0.0f, -1.0f, 0.0f));
	vertex_data.texcoords.push_back(glm::vec2(0.5f, 0.5f));

	/* Bottom */
	for (uint32_t sideCount = 0; sideCount <= slices; ++sideCount, theta += thetaInc)
	{
		vertex_data.positions.push_back(glm::vec3(glm::cos(theta) * radius, -height, -glm::sin(theta) * radius));
		vertex_data.normals  .push_back(glm::vec3(0.0f, -1.0f, 0.0f));
		vertex_data.texcoords.push_back(glm::vec2(glm::cos(theta) * 0.5f + 0.5f, glm::sin(theta) * 0.5f + 0.5f));
	}

	/* Sides */
	float l = glm::sqrt(height * height + radius * radius);

	for (uint32_t stackCount = 0; stackCount <= stacks; ++stackCount)
	{
		float level = float(stackCount) / float(stacks);

		for (uint32_t sliceCount = 0; sliceCount <= slices; ++sliceCount, theta += thetaInc)
		{
			vertex_data.positions.push_back( glm::vec3(glm::cos(theta) * radius * (1.0f - level),
													  -height + height * level,
													  -glm::sin(theta) * radius * (1.0f - level)));
			vertex_data.normals  .push_back( glm::vec3(glm::cos(theta) * height / l, radius / l, -glm::sin(theta) * height / l));
			vertex_data.texcoords.push_back( glm::vec2(float(sliceCount) / float(slices), level));
		}
	}

	uint32_t centerIdx = 0;
	uint32_t idx = 1;

	/* Indices Bottom */
	for (uint32_t sliceCount = 0; sliceCount < slices; ++sliceCount)
	{
		vertex_data.indices.push_back(centerIdx);
		vertex_data.indices.push_back(idx + 1);
		vertex_data.indices.push_back(idx);

		++idx;
	}
	++idx;

	/* Indices Sides */
	for (uint32_t stackCount = 0; stackCount < stacks; ++stackCount)
	{
		for (uint32_t sliceCount = 0; sliceCount < slices; ++sliceCount)
		{
			vertex_data.indices.push_back(idx);
			vertex_data.indices.push_back(idx + 1);
			vertex_data.indices.push_back(idx + slices + 1);

			vertex_data.indices.push_back(idx + 1);
			vertex_data.indices.push_back(idx + slices + 2);
			vertex_data.indices.push_back(idx + slices + 1);

			++idx;
		}

		++idx;
	}

	GenPrimitive(vertex_data);
}

void StaticModel::GenCube(float radius, float texcoord_scale)
{
	VertexData vertex_data;

	float r2 = radius;

	vertex_data.positions =
		{
			glm::vec3(-r2, -r2, -r2),
			glm::vec3(-r2, -r2, +r2),
			glm::vec3(+r2, -r2, +r2),
			glm::vec3(+r2, -r2, -r2),

			glm::vec3(-r2, +r2, -r2),
			glm::vec3(-r2, +r2, +r2),
			glm::vec3(+r2, +r2, +r2),
			glm::vec3(+r2, +r2, -r2),

			glm::vec3(-r2, -r2, -r2),
			glm::vec3(-r2, +r2, -r2),
			glm::vec3(+r2, +r2, -r2),
			glm::vec3(+r2, -r2, -r2),

			glm::vec3(-r2, -r2, +r2),
			glm::vec3(-r2, +r2, +r2),
			glm::vec3(+r2, +r2, +r2),
			glm::vec3(+r2, -r2, +r2),

			glm::vec3(-r2, -r2, -r2),
			glm::vec3(-r2, -r2, +r2),
			glm::vec3(-r2, +r2, +r2),
			glm::vec3(-r2, +r2, -r2),

			glm::vec3(+r2, -r2, -r2),
			glm::vec3(+r2, -r2, +r2),
			glm::vec3(+r2, +r2, +r2),
			glm::vec3(+r2, +r2, -r2)
		};

	vertex_data.normals =
		{
			glm::vec3(0.0f, -1.0f, 0.0f),
			glm::vec3(0.0f, -1.0f, 0.0f),
			glm::vec3(0.0f, -1.0f, 0.0f),
			glm::vec3(0.0f, -1.0f, 0.0f),

			glm::vec3(0.0f, +1.0f, 0.0f),
			glm::vec3(0.0f, +1.0f, 0.0f),
			glm::vec3(0.0f, +1.0f, 0.0f),
			glm::vec3(0.0f, +1.0f, 0.0f),

			glm::vec3(0.0f, 0.0f, -1.0f),
			glm::vec3(0.0f, 0.0f, -1.0f),
			glm::vec3(0.0f, 0.0f, -1.0f),
			glm::vec3(0.0f, 0.0f, -1.0f),

			glm::vec3(0.0f, 0.0f, +1.0f),
			glm::vec3(0.0f, 0.0f, +1.0f),
			glm::vec3(0.0f, 0.0f, +1.0f),
			glm::vec3(0.0f, 0.0f, +1.0f),

			glm::vec3(-1.0f, 0.0f, 0.0f),
			glm::vec3(-1.0f, 0.0f, 0.0f),
			glm::vec3(-1.0f, 0.0f, 0.0f),
			glm::vec3(-1.0f, 0.0f, 0.0f),

			glm::vec3(+1.0f, 0.0f, 0.0f),
			glm::vec3(+1.0f, 0.0f, 0.0f),
			glm::vec3(+1.0f, 0.0f, 0.0f),
			glm::vec3(+1.0f, 0.0f, 0.0f)
		};

	vertex_data.texcoords =
		{
			glm::vec2(0.0f, 0.0f) * texcoord_scale,
			glm::vec2(0.0f, 1.0f) * texcoord_scale,
			glm::vec2(1.0f, 1.0f) * texcoord_scale,
			glm::vec2(1.0f, 0.0f) * texcoord_scale,

			glm::vec2(0.0f, 1.0f) * texcoord_scale,
			glm::vec2(0.0f, 0.0f) * texcoord_scale,
			glm::vec2(1.0f, 0.0f) * texcoord_scale,
			glm::vec2(1.0f, 1.0f) * texcoord_scale,

			glm::vec2(1.0f, 0.0f) * texcoord_scale,
			glm::vec2(1.0f, 1.0f) * texcoord_scale,
			glm::vec2(0.0f, 1.0f) * texcoord_scale,
			glm::vec2(0.0f, 0.0f) * texcoord_scale,

			glm::vec2(0.0f, 0.0f) * texcoord_scale,
			glm::vec2(0.0f, 1.0f) * texcoord_scale,
			glm::vec2(1.0f, 1.0f) * texcoord_scale,
			glm::vec2(1.0f, 0.0f) * texcoord_scale,

			glm::vec2(0.0f, 0.0f) * texcoord_scale,
			glm::vec2(1.0f, 0.0f) * texcoord_scale,
			glm::vec2(1.0f, 1.0f) * texcoord_scale,
			glm::vec2(0.0f, 1.0f) * texcoord_scale,

			glm::vec2(1.0f, 0.0f) * texcoord_scale,
			glm::vec2(0.0f, 0.0f) * texcoord_scale,
			glm::vec2(0.0f, 1.0f) * texcoord_scale,
			glm::vec2(1.0f, 1.0f) * texcoord_scale
		};

	vertex_data.indices =
		{
			0,  2,  1,  0,  3,  2,
			4,  5,  6,  4,  6,  7,
			8,  9,  10, 8,  10, 11,
			12, 15, 14, 12, 14, 13,
			16, 17, 18, 16, 18, 19,
			20, 23, 22, 20, 22, 21
		};

	GenPrimitive(vertex_data);
}

void StaticModel::GenCubeMap(float radius)
{
	VertexData vertex_data;

	float r2 = radius * 0.5f;

	vertex_data.positions =
		{
			// Front
			glm::vec3(-r2, -r2, +r2),
			glm::vec3(+r2, -r2, +r2),
			glm::vec3(+r2, +r2, +r2),
			glm::vec3(-r2, +r2, +r2),
									  // Right
			glm::vec3(+r2, -r2, +r2),
			glm::vec3(+r2, -r2, -r2),
			glm::vec3(+r2, +r2, -r2),
			glm::vec3(+r2, +r2, +r2),
									  // Back
			glm::vec3(-r2, -r2, -r2),
			glm::vec3(-r2, +r2, -r2),
			glm::vec3(+r2, +r2, -r2),
			glm::vec3(+r2, -r2, -r2),
									  // Left
			glm::vec3(-r2, -r2, +r2),
			glm::vec3(+r2, +r2, +r2),
			glm::vec3(-r2, +r2, -r2),
			glm::vec3(-r2, -r2, -r2),
									  // Bottom
			glm::vec3(-r2, -r2, +r2),
			glm::vec3(-r2, -r2, -r2),
			glm::vec3(+r2, -r2, -r2),
			glm::vec3(+r2, -r2, +r2),
									  // Top
			glm::vec3(-r2, +r2, +r2),
			glm::vec3(+r2, +r2, +r2),
			glm::vec3(+r2, +r2, -r2),
			glm::vec3(+r2, -r2, +r2)
		};

	vertex_data.indices =
		{
			0,  2,  1,  0,  3,  2,
			4,  6,  5,  4,  7,  6,
			8,  10, 9,  8,  11, 10,
			12, 14, 13, 12, 15, 14,
			16, 18, 17, 16, 19, 18,
			20, 22, 21, 20, 23, 22
		};

	GenPrimitive(vertex_data);
}

void StaticModel::GenCylinder(float height, float radius, uint32_t slices)
{
	VertexData vertex_data;

	float halfHeight = height * 0.5f;
	glm::vec3 p1 = glm::vec3(0.0f, halfHeight, 0.0f);
	glm::vec3 p2 = -p1;

	float thetaInc = glm::two_pi<float>() / float(slices);
	float theta = 0.0f;
	float sign = -1.0f;

	/* Center bottom */
	vertex_data.positions.push_back(p2);
	vertex_data.normals  .push_back(glm::vec3(0.0f, -1.0f, 0.0f));
	vertex_data.texcoords.push_back(glm::vec2(0.5f, 0.5f));

	/* Bottom */
	for (uint32_t sideCount = 0; sideCount <= slices; ++sideCount, theta += thetaInc)
	{
		vertex_data.positions.push_back(glm::vec3(glm::cos(theta) * radius, -halfHeight, -glm::sin(theta) * radius));
		vertex_data.normals  .push_back(glm::vec3(0.0f, -1.0f, 0.0f));
		vertex_data.texcoords.push_back(glm::vec2(glm::cos(theta) * 0.5f + 0.5f, glm::sin(theta) * 0.5f + 0.5f));
	}

	/* Center top */
	vertex_data.positions.push_back(p1);
	vertex_data.normals  .push_back(glm::vec3(0.0f, 1.0f, 0.0f));
	vertex_data.texcoords.push_back(glm::vec2(0.5f, 0.5f));

	/* Top */
	for (uint32_t sideCount = 0; sideCount <= slices; ++sideCount, theta += thetaInc)
	{
		vertex_data.positions.push_back(glm::vec3(glm::cos(theta) * radius, halfHeight, -glm::sin(theta) * radius));
		vertex_data.normals  .push_back(glm::vec3(0.0f, 1.0f, 0.0f));
		vertex_data.texcoords.push_back(glm::vec2(glm::cos(theta) * 0.5f + 0.5f, glm::sin(theta) * 0.5f + 0.5f));
	}

	/* Sides */
	for (uint32_t sideCount = 0; sideCount <= slices; ++sideCount, theta += thetaInc)
	{
		sign = -1.0f;

		for (int idx = 0; idx < 2; ++idx)
		{
			vertex_data.positions.push_back(glm::vec3(glm::cos(theta) * radius, halfHeight * sign, -glm::sin(theta) * radius));
			vertex_data.normals  .push_back(glm::vec3(glm::cos(theta), 0.0f, -glm::sin(theta)));
			vertex_data.texcoords.push_back(glm::vec2(float(sideCount) / (float)slices, (sign + 1.0f) * 0.5f));

			sign = 1.0f;
		}
	}

	uint32_t centerIdx = 0;
	uint32_t idx = 1;

	/* Indices Bottom */
	for (uint32_t sideCount = 0; sideCount < slices; ++sideCount)
	{
		vertex_data.indices.push_back(centerIdx);
		vertex_data.indices.push_back(idx + 1);
		vertex_data.indices.push_back(idx);

		++idx;
	}
	++idx;

	/* Indices Top */
	centerIdx = idx;
	++idx;

	for (uint32_t sideCount = 0; sideCount < slices; ++sideCount)
	{
		vertex_data.indices.push_back(centerIdx);
		vertex_data.indices.push_back(idx);
		vertex_data.indices.push_back(idx + 1);

		++idx;
	}
	++idx;

	/* Indices Sides */
	for (uint32_t sideCount = 0; sideCount < slices; ++sideCount)
	{
		vertex_data.indices.push_back(idx);
		vertex_data.indices.push_back(idx + 2);
		vertex_data.indices.push_back(idx + 1);

		vertex_data.indices.push_back(idx + 2);
		vertex_data.indices.push_back(idx + 3);
		vertex_data.indices.push_back(idx + 1);

		idx += 2;
	}

	GenPrimitive(vertex_data);
}

void StaticModel::GenPlane(float width, float height, uint32_t slices, uint32_t stacks)
{
	VertexData vertex_data;

	float widthInc  = width  / float(slices);
	float heightInc = height / float(stacks);

	float w = -width * 0.5f;
	float h = -height * 0.5f;

	for (uint32_t stack_idx = 0; stack_idx <= stacks; ++stack_idx, h += heightInc)
	{
		for (uint32_t slice_idx = 0; slice_idx <= slices; ++slice_idx, w += widthInc)
		{
			vertex_data.positions.push_back(glm::vec3(w, 0.0f, h));
			vertex_data.normals  .push_back(glm::vec3(0.0f, 1.0f, 0.0f));
			vertex_data.texcoords.push_back(glm::vec2(slice_idx, stack_idx));
		}
		w = -width * 0.5f;
	}

	uint32_t idx = 0;

	for (uint32_t stack_idx = 0; stack_idx < stacks; ++stack_idx)
	{
		for (uint32_t slice_idx = 0; slice_idx < slices; ++slice_idx)
		{
			vertex_data.indices.push_back(idx);
			vertex_data.indices.push_back(idx + slices + 1);
			vertex_data.indices.push_back(idx + 1);

			vertex_data.indices.push_back(idx + 1);
			vertex_data.indices.push_back(idx + slices + 1);
			vertex_data.indices.push_back(idx + slices + 2);

			++idx;
		}

		++idx;
	}

	GenPrimitive(vertex_data);
}

void StaticModel::GenPlaneGrid(float width, float height, uint32_t slices, uint32_t stacks)
{
	m_draw_mode = DrawMode::LINES;

	VertexData vertex_data;

	float widthInc = width / float(slices);
	float heightInc = height / float(stacks);

	float w = -width * 0.5f;
	float h = -height * 0.5f;

	for (uint32_t stack_idx = 0; stack_idx <= stacks; ++stack_idx, h += heightInc)
	{
		for (uint32_t slice_idx = 0; slice_idx <= slices; ++slice_idx, w += widthInc)
		{
			vertex_data.positions.push_back(glm::vec3(w   , 0.0f, h   ));
			vertex_data.normals  .push_back(glm::vec3(0.0f, 1.0f, 0.0f));
			vertex_data.texcoords.push_back(glm::vec2(slice_idx, stack_idx));
		}
		w = -width * 0.5f;
	}

	uint32_t idx = 0;

	for (uint32_t stack_idx = 0; stack_idx < stacks; ++stack_idx)
	{
		for (uint32_t slice_idx = 0; slice_idx < slices; ++slice_idx)
		{
			vertex_data.indices.push_back(idx);
			vertex_data.indices.push_back(idx + 1);

			vertex_data.indices.push_back(idx + 1);
			vertex_data.indices.push_back(idx + slices + 2);

			vertex_data.indices.push_back(idx + slices + 2);
			vertex_data.indices.push_back(idx + slices + 1);

			vertex_data.indices.push_back(idx + slices + 1);
			vertex_data.indices.push_back(idx);

			++idx;
		}

		++idx;
	}
	GenPrimitive(vertex_data, false);
}

void StaticModel::GenSphere(float radius, uint32_t slices)
{
	VertexData vertex_data;

	float deltaPhi = glm::two_pi<float>() / static_cast<float>(slices);

	uint32_t parallels = static_cast<uint32_t>(float(slices) * 0.5f);

	for (uint32_t par_idx = 0; par_idx <= parallels; ++par_idx)
	{
		for (uint32_t slice_idx = 0; slice_idx <= slices; ++slice_idx)
		{
			vertex_data.positions.push_back(glm::vec3(radius * glm::sin(deltaPhi * float(par_idx)) * glm::sin(deltaPhi * float(slice_idx)),
													  radius * glm::cos(deltaPhi * float(par_idx)),
													  radius * glm::sin(deltaPhi * float(par_idx)) * glm::cos(deltaPhi * float(slice_idx))));
			vertex_data.normals  .push_back(glm::vec3(radius * glm::sin(deltaPhi * float(par_idx)) * glm::sin(deltaPhi * float(slice_idx)) / radius,
													radius * glm::cos(deltaPhi * float(par_idx)) / radius,
													radius * glm::sin(deltaPhi * float(par_idx)) * glm::cos(deltaPhi * float(slice_idx)) / radius));
			vertex_data.texcoords.push_back(glm::vec2(       float(slice_idx) / float(slices),
													  1.0f - float(par_idx) / float(parallels)));
		}
	}

	for (uint32_t par_idx = 0; par_idx < parallels; ++par_idx)
	{
		for (uint32_t slice_idx = 0; slice_idx < slices; ++slice_idx)
		{
			vertex_data.indices.push_back(par_idx       * (slices + 1) + slice_idx);
			vertex_data.indices.push_back((par_idx + 1) * (slices + 1) + slice_idx);
			vertex_data.indices.push_back((par_idx + 1) * (slices + 1) + (slice_idx + 1));

			vertex_data.indices.push_back(par_idx       * (slices + 1) + slice_idx);
			vertex_data.indices.push_back((par_idx + 1) * (slices + 1) + (slice_idx + 1));
			vertex_data.indices.push_back(par_idx       * (slices + 1) + (slice_idx + 1));
		}
	}

	GenPrimitive(vertex_data);
}

void StaticModel::GenTorus(float innerRadius, float outerRadius, uint32_t slices, uint32_t stacks)
{
	VertexData vertex_data;

	float phi   = 0.0f;
	float theta = 0.0f;

	float cos2PIp = 0.0f;
	float sin2PIp = 0.0f;
	float cos2PIt = 0.0f;
	float sin2PIt = 0.0f;

	float torusRadius = (outerRadius - innerRadius) * 0.5f;
	float centerRadius = outerRadius - torusRadius;

	float phiInc = 1.0f / float(slices);
	float thetaInc = 1.0f / float(stacks);

	vertex_data.positions.reserve((stacks + 1) * (slices + 1));
	vertex_data.texcoords.reserve((stacks + 1) * (slices + 1));
	vertex_data.normals.reserve((stacks + 1) * (slices + 1));
	vertex_data.tangents.reserve((stacks + 1) * (slices + 1));
	vertex_data.indices.reserve(stacks * slices * 2 * 3);

	for (uint32_t sideCount = 0; sideCount <= slices; ++sideCount, phi += phiInc)
	{
		cos2PIp = glm::cos(glm::two_pi<float>() * phi);
		sin2PIp = glm::sin(glm::two_pi<float>() * phi);

		theta = 0.0f;
		for (uint32_t faceCount = 0; faceCount <= stacks; ++faceCount, theta += thetaInc)
		{
			cos2PIt = glm::cos(glm::two_pi<float>() * theta);
			sin2PIt = glm::sin(glm::two_pi<float>() * theta);

			vertex_data.positions.push_back(glm::vec3((centerRadius + torusRadius * cos2PIt) * cos2PIp,
													  (centerRadius + torusRadius * cos2PIt) * sin2PIp,
													  torusRadius * sin2PIt));

			vertex_data.normals.push_back(glm::vec3(cos2PIp * cos2PIt,
													sin2PIp * cos2PIt,
													sin2PIt));

			vertex_data.texcoords.push_back(glm::vec2(phi, theta));
		}
	}

	for (uint32_t sideCount = 0; sideCount < slices; ++sideCount)
	{
		for (uint32_t faceCount = 0; faceCount < stacks; ++faceCount)
		{
			uint32_t v0 = sideCount       * (stacks + 1) + faceCount;
			uint32_t v1 = (sideCount + 1) * (stacks + 1) + faceCount;
			uint32_t v2 = (sideCount + 1) * (stacks + 1) + (faceCount + 1);
			uint32_t v3 = sideCount       * (stacks + 1) + (faceCount + 1);

			vertex_data.indices.push_back(v0);
			vertex_data.indices.push_back(v1);
			vertex_data.indices.push_back(v2);

			vertex_data.indices.push_back(v0);
			vertex_data.indices.push_back(v2);
			vertex_data.indices.push_back(v3);
		}
	}

	GenPrimitive(vertex_data);
}

/* Code courtesy of: https://prideout.net/blog/old/blog/index.html@tag=toon-shader.html */
void StaticModel::GenTrefoilKnot(uint32_t slices, uint32_t stacks)
{
	VertexData vertex_data;

	auto evaluate_trefoil = [](float s, float t)
	{
		const float a = 0.5f;
		const float b = 0.3f;
		const float c = 0.5f;
		const float d = 0.1f;
		const float u = (1 - s) * 2 * glm::two_pi<float>();
		const float v = t * glm::two_pi<float>();
		const float r = a + b * std::cos(1.5f * u);
		const float x = r * std::cos(u);
		const float y = r * std::sin(u);
		const float z = c * std::sin(1.5f * u);

		glm::vec3 dv;
		dv.x = -1.5f * b * std::sin(1.5f * u) * std::cos(u) -
			(a + b * std::cos(1.5f * u)) * std::sin(u);
		dv.y = -1.5f * b * std::sin(1.5f * u) * std::sin(u) +
			(a + b * std::cos(1.5f * u)) * std::cos(u);
		dv.z =  1.5f * c * std::cos(1.5f * u);

		glm::vec3 q   = glm::normalize(dv);
		glm::vec3 qvn = glm::normalize(glm::vec3(q.y, -q.x, 0));
		glm::vec3 ww  = glm::cross(qvn, q);

		glm::vec3 range;
		range.x = x + d * (qvn.x * std::cos(v) + ww.x * std::sin(v));
		range.y = y + d * (qvn.y * std::cos(v) + ww.y * std::sin(v));
		range.z = z + d * ww.z * std::sin(v);

		return range;
	};

	float ds = 1.f / float(slices);
	float dt = 1.f / float(stacks);

	const float E = 0.01f;

		   // The upper bounds in these loops are tweaked to reduce the
		   // chance of precision error causing an incorrect # of iterations.

	for (float s = 0; s < 1.0 - ds / 2.0; s += ds)
	{
		for (float t = 0; t < 1.0 - dt / 2.0; t += dt)
		{
			glm::vec3 p = evaluate_trefoil(s, t);
			glm::vec3 u = evaluate_trefoil(s + E, t) - p;
			glm::vec3 v = evaluate_trefoil(s, t + E) - p;
			glm::vec3 n = glm::normalize(glm::cross(v, u));

			vertex_data.positions.push_back(p);
			vertex_data.normals  .push_back(n);
			vertex_data.texcoords.push_back(glm::vec2(s, t));
		}
	}

	uint32_t n            = 0;
	auto vertex_count = vertex_data.positions.size();

	for (uint32_t slice_idx = 0; slice_idx < slices; ++slice_idx)
	{
		for (uint32_t stack_idx = 0; stack_idx < stacks; ++stack_idx)
		{
			vertex_data.indices.push_back(n + stack_idx);
			vertex_data.indices.push_back(n + (stack_idx + 1) % stacks);
			vertex_data.indices.push_back((n + stack_idx + stacks) % vertex_count);

			vertex_data.indices.push_back((n + stack_idx + stacks) % vertex_count);
			vertex_data.indices.push_back((n + (stack_idx + 1) % stacks) % vertex_count);
			vertex_data.indices.push_back((n + (stack_idx + 1) % stacks + stacks) % vertex_count);
		}

		n += stacks;
	}

	GenPrimitive(vertex_data);
}

/* Implementation inspired by: https://blackpawn.com/texts/pqtorus/default.html */
void StaticModel::GenPQTorusKnot(uint32_t slices, uint32_t stacks, int p, int q, float knot_r, float tube_r)
{
	VertexData vertex_data;

	float theta      = 0;
	float theta_step = glm::two_pi<float>() / float(slices);

	float phi      = -3.14f / 4.f;
	float phi_step = glm::two_pi<float>() / float(stacks);

	if (p < 1)
		p = 1;

	if (q < 0)
		q = 0;

	for (uint32_t slice = 0; slice <= slices; ++slice, theta += theta_step)
	{
		phi = -3.14f / 4.f;

		float r = knot_r * (0.5f * (2 + std::sin(float(q) * theta)));
		auto  P = glm::vec3(std::cos(float(p) * theta), std::cos(float(q) * theta), std::sin(float(p) * theta)) * r;

		float theta_next = theta + theta_step * 1.f;
		r     = knot_r * (0.5f * (2.f + std::sin(float(q) * theta_next)));
		auto P_next     = glm::vec3(std::cos(float(p) * theta_next), std::cos(float(q) * theta_next), std::sin(float(p) * theta_next)) * r;

		auto T = P_next - P;
		auto N = P_next + P;
		auto B = glm::normalize(glm::cross(T, N));
		N = glm::normalize(glm::cross(B, T)); /* corrected normal */

		for (uint32_t stack = 0; stack <= stacks; ++stack, phi += phi_step)
		{
			glm::vec2 circle_vertex_position = glm::vec2(glm::cos(phi), glm::sin(phi)) * tube_r;

			vertex_data.positions.push_back(N * circle_vertex_position.x + B * circle_vertex_position.y + P);
			vertex_data.normals  .push_back(glm::normalize(vertex_data.positions[stack] - P));
			vertex_data.texcoords.push_back(glm::vec2(float(slice) / float(slices), 1.f - float(stack) / float(stacks)));
		}
	}

	for (uint32_t slice = 0; slice < slices; ++slice)
	{
		for (uint32_t stack = 0; stack < stacks; ++stack)
		{
			uint32_t v0 = slice * (stacks + 1) + stack;
			uint32_t v1 = (slice + 1) * (stacks + 1) + stack;
			uint32_t v2 = (slice + 1) * (stacks + 1) + (stack + 1);
			uint32_t v3 = slice * (stacks + 1) + (stack + 1);

			vertex_data.indices.push_back(v2);
			vertex_data.indices.push_back(v1);
			vertex_data.indices.push_back(v0);

			vertex_data.indices.push_back(v3);
			vertex_data.indices.push_back(v2);
			vertex_data.indices.push_back(v0);
		}
	}

	GenPrimitive(vertex_data);
}

void StaticModel::GenQuad(float width, float height)
{
	m_draw_mode = DrawMode::TRIANGLE_STRIP;

	VertexData vertex_data;

	float halfWidth  = width * 0.5f;
	float halfHeight = height * 0.5f;

	vertex_data.positions.push_back(glm::vec3(-halfWidth, 0.0f, -halfHeight));
	vertex_data.positions.push_back(glm::vec3(-halfWidth, 0.0f, halfHeight));
	vertex_data.positions.push_back(glm::vec3(halfWidth, 0.0f, -halfHeight));
	vertex_data.positions.push_back(glm::vec3(halfWidth, 0.0f, halfHeight));

	vertex_data.normals.push_back(glm::vec3(0.0f, 1.0f, 0.0f));
	vertex_data.normals.push_back(glm::vec3(0.0f, 1.0f, 0.0f));
	vertex_data.normals.push_back(glm::vec3(0.0f, 1.0f, 0.0f));
	vertex_data.normals.push_back(glm::vec3(0.0f, 1.0f, 0.0f));

	vertex_data.texcoords.push_back(glm::vec2(0.0f, 1.0f));
	vertex_data.texcoords.push_back(glm::vec2(0.0f, 0.0f));
	vertex_data.texcoords.push_back(glm::vec2(1.0f, 1.0f));
	vertex_data.texcoords.push_back(glm::vec2(1.0f, 0.0f));

	vertex_data.indices.push_back(0);
	vertex_data.indices.push_back(1);
	vertex_data.indices.push_back(2);
	vertex_data.indices.push_back(3);

	GenPrimitive(vertex_data, false);
}

void StaticModel::configureInstanceAttributes(InstanceAttributes &inst_attrs, size_t stride) const
{
	if(not inst_attrs)
	{
		assert(stride);
		inst_attrs.config_with_vao(m_vao_name, stride);
		// caller is expected to do the apropriate inst_attrs.add() calls
	}
	else
		assert(inst_attrs.stride() == stride);
}

}
