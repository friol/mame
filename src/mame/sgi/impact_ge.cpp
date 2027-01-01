// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    SGI Impact (MGRAS) geometry and raster engines

    The OpenGL library sends its calls almost unchanged to the board, as a
    header with the command number and the length followed by the arguments:

    31      data block, with a 20 bit length, that belongs to the last command
    30-29   number of missing components
    28      integer components
    27      signed
    26      normalised
    24, 23  16 or 8 bit components
    22-8    command
    7-0     length in bytes

    On the real board microcode in the GE11 chips turns this into commands for
    the RE4 raster engine. That microcode is not run here, its function is
    implemented directly instead.

    TODO:
    - texture mapping (not fitted to the SI board)
    - evaluators, selection and feedback, pixel transfers
    - antialiased points, lines and polygons
    - the results are not bit exact

**********************************************************************/

#include "emu.h"
#include "impact_ge.h"

#include <numbers>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>

namespace {

float to_float(u32 data)
{
	return std::bit_cast<float>(data);
}

float dot(float const *a, float const *b)
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

void normalize(float *v)
{
	float const length = dot(v, v);

	if (length > 0)
	{
		float const scale = 1 / std::sqrt(length);

		v[0] *= scale;
		v[1] *= scale;
		v[2] *= scale;
	}
}

// functions are numbered from NEVER to ALWAYS
template <typename T> bool compare(unsigned func, T a, T b)
{
	return (BIT(func, 0) && a < b) || (BIT(func, 1) && a == b) || (BIT(func, 2) && a > b);
}

} // anonymous namespace


void impact_ge::reset(state &s)
{
	std::fill_n(reinterpret_cast<u32 *>(&s), STATE_WORDS, 0);

	std::fill_n(s.color, 4, 1.0f);
	s.normal[2] = 1;
	s.texcoord[3] = 1;
	s.index = 1;
	s.edge = 1;
	s.matrix_mode = 0x1700;
	for (auto &stack : s.matrix)
		for (auto &m : stack)
			m[0] = m[5] = m[10] = m[15] = 1;
	std::fill_n(s.scene_ambient, 3, 0.2f);
	s.scene_ambient[3] = 1;
	for (unsigned i = 0; i < 8; i++)
	{
		light &l = s.lights[i];

		l.ambient[3] = l.diffuse[3] = l.specular[3] = 1;
		if (!i)
			for (unsigned j = 0; j < 3; j++)
				l.diffuse[j] = l.specular[j] = 1;
		l.position[2] = 1;
		l.direction[2] = -1;
		l.cutoff = 180;
		l.attenuation[0] = 1;
	}
	for (material &m : s.materials)
	{
		std::fill_n(m.ambient, 3, 0.2f);
		std::fill_n(m.diffuse, 3, 0.8f);
		m.ambient[3] = m.diffuse[3] = m.specular[3] = m.emission[3] = 1;
	}
	s.color_material_face = 0x408;
	s.color_material_mode = 0x1602;
	s.depth_far = 1;
	s.primitive = PRIMITIVE_NONE;
	s.smooth = 1;
	s.front_face = 0x901;
	s.cull_face = 0x405;
	s.polygon_mode[0] = s.polygon_mode[1] = 0x1b02;
	s.point_size = s.line_width = 1;
	s.line_pattern = 0xffff;
	std::fill_n(s.polygon_pattern, 32, ~0U);
	s.alpha_func = 7;
	s.stencil_func = 7;
	s.stencil_compare = s.stencil_mask = 0xff;
	s.depth_func = 1;
	s.depth_mask = 1;
	s.blend_src = 1;
	s.blend_equation = 0x8006;
	s.logic_op = 3;
	s.dither = 1;
	s.color_mask = 15;
	s.index_mask = 0xfff;
	s.draw_buffer[0] = s.draw_buffer[1] = 1;
	s.fog_mode = 0x800;
	s.fog_density = 1;
	s.fog_end = 1;
	s.clear_depth = 0xff'ffff;
	s.raster[3] = 1;
	s.raster_valid = 1;
}

// unpacks the components of a vertex attribute
unsigned impact_ge::unpack(u32 header, unsigned count, u32 const *data, float (&v)[4])
{
	unsigned const components = 4 - BIT(header, 29, 2);

	v[0] = v[1] = v[2] = 0;
	v[3] = 1;
	for (unsigned i = 0; i < components; i++)
	{
		unsigned const bits = BIT(header, 23) ? 8 : BIT(header, 24) ? 16 : 32;
		unsigned const word = i * bits / 32;

		if (word >= count)
			break;

		if (!BIT(header, 28))
		{
			v[i] = to_float(data[word]);
			continue;
		}

		u32 const raw = data[word] << (i * bits % 32);
		if (BIT(header, 27))
		{
			double const value = s32(raw) >> (32 - bits);

			v[i] = BIT(header, 26) ? (2 * value + 1) / double((u64(1) << bits) - 1) : value;
		}
		else
		{
			double const value = raw >> (32 - bits);

			v[i] = BIT(header, 26) ? value / double((u64(1) << bits) - 1) : value;
		}
	}

	return components;
}


//**************************************************************************
//  COMMANDS
//**************************************************************************

bool impact_ge::command(target const &t, u32 command, u32 header, unsigned count, u32 const *data)
{
	state &s = m_state;
	float f[16];

	m_target = t;
	update_bounds();
	m_mask = write_mask();
	for (unsigned i = 0; i < std::size(f); i++)
		f[i] = (i < count) ? to_float(data[i]) : 0;

	switch (command)
	{
	case 0x00: // Vertex
		{
			float v[4];
			unpack(header, count, data, v);
			position(v);
		}
		break;
	case 0x02: // Color, or Index
		{
			float v[4];
			if (unpack(header, count, data, v) == 1 || (header & 0xff) < 3 || (!BIT(header, 28) && count == 1))
				s.index = v[0];
			else
			{
				std::copy_n(v, 4, s.color);
				if (s.color_material)
					apply_color_material();
			}
		}
		break;
	case 0x07: // Normal
		{
			float v[4];
			unpack(header, count, data, v);
			std::copy_n(v, 3, s.normal);
		}
		break;
	case 0x08: // TexCoord
		unpack(header, count, data, s.texcoord);
		break;

	case 0x0b: // ends a group of state changes
	case 0x0c: // starts it, or no polygon stipple
		break;
	case 0x0d: s.lighting = 1; break;
	case 0x0e: s.lighting = 0; break;
	case 0x0f: s.edge = 1; break;
	case 0x10: s.edge = 0; break;

	case 0x12: if (data[0] < 8) std::copy_n(&f[1], 4, s.lights[data[0]].ambient); break;
	case 0x13: if (data[0] < 8) std::copy_n(&f[1], 4, s.lights[data[0]].diffuse); break;
	case 0x14: if (data[0] < 8) std::copy_n(&f[1], 4, s.lights[data[0]].specular); break;
	case 0x4f: if (data[0] < 8) multiply(s.matrix[0][s.depth[0]], &f[1], s.lights[data[0]].position); break;
	case 0x50:
		if (data[0] < 8)
		{
			float const *const m = s.matrix[0][s.depth[0]];
			float *const d = s.lights[data[0]].direction;

			for (unsigned i = 0; i < 3; i++)
				d[i] = m[i] * f[1] + m[i + 4] * f[2] + m[i + 8] * f[3];
			::normalize(d);
		}
		break;
	case 0x51: if (data[0] < 8) s.lights[data[0]].exponent = f[1]; break;
	case 0x52: if (data[0] < 8) s.lights[data[0]].cutoff = f[1]; break;
	case 0x53: case 0x54: case 0x55:
		if (data[0] < 8)
			s.lights[data[0]].attenuation[command - 0x53] = f[1];
		break;
	case 0x57: std::copy_n(f, 3, s.scene_ambient); break;
	case 0x58: s.local_viewer = data[0]; break;
	case 0x59: s.two_side = data[0]; break;
	case 0x71: if (data[0] < 8) s.lights[data[0]].enable = 1; break;
	case 0xa0: if (data[0] < 8) s.lights[data[0]].enable = 0; break;
	case 0x11: // Material
		for (unsigned i = 0; i < 2; i++)
		{
			if (data[0] != 0x408 && data[0] != 0x404 + i)
				continue;

			material &m = s.materials[i];
			switch (data[1])
			{
			case 0x1200: std::copy_n(&f[2], 4, m.ambient); break;
			case 0x1201: std::copy_n(&f[2], 4, m.diffuse); break;
			case 0x1202: std::copy_n(&f[2], 4, m.specular); break;
			case 0x1600: std::copy_n(&f[2], 4, m.emission); break;
			case 0x1601: m.shininess = f[2]; break;
			case 0x1602:
				std::copy_n(&f[2], 4, m.ambient);
				std::copy_n(&f[2], 4, m.diffuse);
				break;
			}
		}
		break;
	case 0xbf: case 0xc0: case 0xc1: // ColorMaterial for front, back or both
		s.color_material_face = (command == 0xc1) ? 0x408 : command - 0xbf + 0x404;
		s.color_material_mode = data[0];
		if (s.color_material)
			apply_color_material();
		break;
	case 0xc2:
		s.color_material = 1;
		apply_color_material();
		break;
	case 0xc3: s.color_material = 0; break;

	case 0x15: clear(true, false, false); break;
	case 0x4a: clear(false, true, false); break;
	case 0x4c: clear(false, false, true); break;

	case 0x16: case 0x17: case 0x18: case 0x19: case 0x1a: // Begin
	case 0x1b: case 0x1c: case 0x1d: case 0x1e: case 0x1f:
		{
			// points, lines, strip, loop, triangles, strip, fan, quads, strip, polygon
			static constexpr u8 primitives[] = { 0, 1, 3, 2, 4, 5, 6, 7, 8, 9 };

			s.primitive = primitives[command - 0x16];
			s.vertices = s.parity = 0;
			s.stipple_phase = 0;
		}
		break;
	case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: // End
	case 0x25: case 0x26: case 0x27: case 0x28: case 0x29: case 0xcc:
		end();
		break;

	case 0x2a: s.matrix_mode = data[0]; break;
	case 0x2b: std::copy_n(f, 16, matrix()); break;
	case 0x2c:
		std::fill_n(f, 16, 0.0f);
		f[0] = f[5] = f[10] = f[15] = 1;
		std::copy_n(f, 16, matrix());
		break;
	case 0x2d: matrix_multiply(f); break;
	case 0x2e:
	case 0x2f:
		{
			unsigned const stack = (s.matrix_mode - 0x1700) % 3;

			s.normal_valid = 0;
			if (command == 0x2e)
			{
				if (s.depth[stack])
					s.depth[stack]--;
				else
					s.error = 0x504;
			}
			else if (s.depth[stack] < STACK_DEPTH[stack] - 1)
			{
				std::copy_n(s.matrix[stack][s.depth[stack]], 16, s.matrix[stack][s.depth[stack] + 1]);
				s.depth[stack]++;
			}
			else
				s.error = 0x503;
		}
		break;
	case 0x30: // Rotate
		{
			float axis[3] = { f[1], f[2], f[3] };
			float const angle = f[0] * (std::numbers::pi_v<float> / 180), c = std::cos(angle), d = std::sin(angle), e = 1 - c;
			::normalize(axis);
			float const x = axis[0], y = axis[1], z = axis[2];
			float const m[16] = {
				x * x * e + c,     y * x * e + z * d, x * z * e - y * d, 0,
				x * y * e - z * d, y * y * e + c,     y * z * e + x * d, 0,
				x * z * e + y * d, y * z * e - x * d, z * z * e + c,     0,
				0, 0, 0, 1 };
			matrix_multiply(m);
		}
		break;
	case 0x31: // Scale
		{
			float const m[16] = { f[0], 0, 0, 0, 0, f[1], 0, 0, 0, 0, f[2], 0, 0, 0, 0, 1 };
			matrix_multiply(m);
		}
		break;
	case 0x32: // Translate
		{
			float const m[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, f[0], f[1], f[2], 1 };
			matrix_multiply(m);
		}
		break;
	case 0x33:
		for (unsigned i = 0; i < 4; i++)
			s.viewport[i] = s32(data[i]);
		break;
	case 0x34: // Frustum
		{
			float const w = f[1] - f[0], h = f[3] - f[2], d = f[5] - f[4];
			float const m[16] = {
				2 * f[4] / w, 0, 0, 0, 0, 2 * f[4] / h, 0, 0,
				(f[1] + f[0]) / w, (f[3] + f[2]) / h, -(f[5] + f[4]) / d, -1,
				0, 0, -2 * f[5] * f[4] / d, 0 };
			matrix_multiply(m);
		}
		break;
	case 0x35: // Ortho
		{
			float const w = f[1] - f[0], h = f[3] - f[2], d = f[5] - f[4];
			float const m[16] = {
				2 / w, 0, 0, 0, 0, 2 / h, 0, 0, 0, 0, -2 / d, 0,
				-(f[1] + f[0]) / w, -(f[3] + f[2]) / h, -(f[5] + f[4]) / d, 1 };
			matrix_multiply(m);
		}
		break;
	case 0x36: break; // Flush
	case 0xee: // GetMaterial
		{
			material const &m = s.materials[data[0] == 0x405];

			switch (data[1])
			{
			case 0x1200: std::copy_n(m.ambient, 4, s.query); break;
			case 0x1201: std::copy_n(m.diffuse, 4, s.query); break;
			case 0x1202: std::copy_n(m.specular, 4, s.query); break;
			case 0x1600: std::copy_n(m.emission, 4, s.query); break;
			case 0x1601: s.query[0] = m.shininess; break;
			}
		}
		break;
	case 0xef: // GetLight
		{
			light const &l = s.lights[data[0] & 7];

			switch (data[1])
			{
			case 0x1200: std::copy_n(l.ambient, 4, s.query); break;
			case 0x1201: std::copy_n(l.diffuse, 4, s.query); break;
			case 0x1202: std::copy_n(l.specular, 4, s.query); break;
			case 0x1203: std::copy_n(l.position, 4, s.query); break;
			case 0x1204: std::copy_n(l.direction, 3, s.query); break;
			case 0x1205: s.query[0] = l.exponent; break;
			case 0x1206: s.query[0] = l.cutoff; break;
			case 0x1207: case 0x1208: case 0x1209: s.query[0] = l.attenuation[data[1] - 0x1207]; break;
			}
		}
		break;
	case 0x94: // Bitmap, the data follows
		s.bitmap_width = s.raster_valid ? data[1] : 0;
		s.bitmap_height = data[2];
		s.bitmap_x = std::floor(s.raster[0] - f[3]);
		s.bitmap_y = std::floor(s.raster[1] - f[4]);
		s.raster[0] += f[5];
		s.raster[1] += f[6];
		break;
	case 0xd6: // movement of the raster position
		s.raster[0] += f[0];
		s.raster[1] += f[1];
		break;
	case 0x38: // RasterPos
		{
			float p[4], eye[4];
			vertex v;

			unpack(header, count, data, p);
			multiply(s.matrix[0][s.depth[0]], p, eye);
			std::copy_n(eye, 4, v.eye);
			multiply(s.matrix[1][s.depth[1]], eye, v.clip);
			s.raster_valid = 1;
			for (unsigned i = 0; i < 12 && s.raster_valid; i++)
				if ((i < 6 || BIT(s.clip_enable, i - 6)) && clip_distance(v, i, s) < 0)
					s.raster_valid = 0;
			if (s.raster_valid)
			{
				shade(v);
				project(v);
				s.raster[0] = v.x;
				s.raster[1] = v.y;
				s.raster[2] = v.z;
				s.raster[3] = v.clip[3];
				s.raster_distance = std::abs(v.eye[2]);
				s.raster_fog = v.fog;
				std::copy_n(v.color[0], 4, s.raster_color);
			}
		}
		break;
	case 0x39:
		for (unsigned i = 0; i < 4; i++)
			s.scissor[i] = s32(data[i]);
		break;
	case 0x3a: s.stencil_mask = data[0]; break;
	case 0x3b: s.color_mask = data[0]; break;
	case 0x3c: s.depth_mask = data[0]; break;
	case 0x3d: s.index_mask = data[0]; break;
	case 0x3e: s.alpha_func = data[0]; s.alpha_ref = data[1]; break;
	case 0x3f: s.blend_src = data[0]; s.blend_dst = data[1]; break;
	case 0x40: s.logic_op = data[0]; break;
	case 0x41:
		s.stencil_func = data[0];
		s.stencil_ref = data[1] & 0xff;
		s.stencil_compare = data[2] & 0xff;
		break;
	case 0x42: std::copy_n(data, 3, s.stencil_op); break;
	case 0x43: s.depth_func = data[0]; break;
	case 0x44: break; // ReadBuffer
	case 0x45: s.line_width = f[0]; break;
	case 0x46: s.line_factor = data[0]; s.line_pattern = data[1]; break;
	case 0x47: s.smooth = (data[0] != 0x1d00); break;
	case 0x48: s.depth_near = f[0]; s.depth_far = f[1]; break;
	case 0x49: std::copy_n(data, 3, s.draw_buffer); break;
	case 0x4d: s.point_size = f[0]; break;
	case 0x4e: std::copy_n(data, 32, s.polygon_pattern); break;
	case 0x56: s.front_face = data[0]; break;
	case 0x60: s.blend_equation = data[0]; break;
	case 0x63: s.error = 0; break;
	case 0x64: s.alpha_enable = data[0]; break;
	case 0x65: s.blend_enable = data[0]; break;
	case 0x66: s.depth_enable = data[0]; break;
	case 0x67: s.dither = data[0]; break;
	case 0x68: s.fog_enable = data[0]; break;
	case 0x69: break; // line antialiasing
	case 0x6a: s.line_stipple = data[0]; break;
	case 0x6b: s.logic_enable = data[0]; break;
	case 0x6c: break; // point antialiasing
	case 0x6d: s.polygon_stipple = data[0]; break;
	case 0x6e: s.scissor_enable = data[0]; break;
	case 0x6f: s.stencil_enable = data[0]; break;
	case 0x72: s.cull = 1; break;
	case 0x73: s.cull = 0; break;
	case 0x74: s.cull_face = data[0]; break;
	case 0xa3: s.normalize = data[0]; break;
	case 0xa5: // ClipPlane, kept in eye coordinates
		if (data[0] - 0x3000 < 6)
		{
			// the plane is transformed by the inverse of the matrix
			double m[4][8];
			float const *const mv = s.matrix[0][s.depth[0]];

			for (unsigned i = 0; i < 4; i++)
				for (unsigned j = 0; j < 8; j++)
					m[i][j] = (j < 4) ? mv[j * 4 + i] : (j - 4 == i);
			for (unsigned i = 0; i < 4; i++)
			{
				unsigned pivot = i;
				for (unsigned j = i + 1; j < 4; j++)
					if (std::abs(m[j][i]) > std::abs(m[pivot][i]))
						pivot = j;
				if (m[pivot][i] == 0)
					return true;
				std::swap(m[i], m[pivot]);
				for (unsigned k = 8; k-- > i; )
					m[i][k] /= m[i][i];
				for (unsigned j = 0; j < 4; j++)
					if (j != i)
						for (unsigned k = 8; k-- > i; )
							m[j][k] -= m[j][i] * m[i][k];
			}
			for (unsigned i = 0; i < 4; i++)
			{
				double sum = 0;
				for (unsigned j = 0; j < 4; j++)
					sum += f[1 + j] * m[j][4 + i];
				s.clip_plane[data[0] - 0x3000][i] = sum;
			}
		}
		break;
	case 0xa6: s.clip_enable |= 1 << (data[0] & 7); break;
	case 0xa7: s.clip_enable &= ~(1 << (data[0] & 7)); break;
	case 0xa8: // PolygonMode
		if (data[0] != 0x405)
			s.polygon_mode[0] = data[1];
		if (data[0] != 0x404)
			s.polygon_mode[1] = data[1];
		break;
	case 0xb4: std::copy_n(f, 4, s.fog_color); break;
	case 0xb5: s.fog_start = f[0]; break;
	case 0xb6: s.fog_end = f[0]; break;
	case 0xb7: s.fog_density = f[0]; break;
	case 0xb9: s.fog_mode = data[0]; break;
	case 0xba: std::copy_n(f, 4, s.clear_color); break;
	case 0xbc: s.clear_depth = data[0] & 0xff'ffff; break;
	case 0xbd: s.clear_index = f[0]; break;
	case 0xbe: s.clear_stencil = data[0] & 0xff; break;
	case 0xd9: std::copy_n(f, 4, s.blend_color); break;
	case 0xe7: s.offset_factor = f[0]; s.offset_units = f[1]; break;
	case 0xe8: s.offset_enable = data[0]; break;
	default:
		return false;
	}

	return true;
}

// attributes of the next vertex
u32 impact_ge::current(unsigned which, bool index) const
{
	state const &s = m_state;

	if (which == 4 && index)
		return std::bit_cast<u32>(s.index);
	else if (which >= 4 && which < 8)
		return std::bit_cast<u32>(s.color[which - 4]);
	else if (which >= 8 && which < 11)
		return std::bit_cast<u32>(s.normal[which - 8]);
	else if (which >= 11 && which < 15)
		return std::bit_cast<u32>(s.texcoord[which - 11]);
	else if (which == 15)
		return s.edge ? 0x01c0'0000 : 0;
	else
		return 0;
}

void impact_ge::save(u32 *data) const
{
	u32 const *const source = reinterpret_cast<u32 const *>(&m_state);
	unsigned const matrix = offsetof(state, matrix) / 4;

	data = std::copy_n(source, matrix, data);
	for (unsigned i = 0; i < 3; i++)
		data = std::copy_n(&source[matrix + i * 32 * 16], STACK_DEPTH[i] * 16, data);
	std::copy(&source[matrix + 3 * 32 * 16], &source[STATE_WORDS], data);
}

void impact_ge::load(u32 const *data)
{
	u32 *const target = reinterpret_cast<u32 *>(&m_state);
	unsigned const matrix = offsetof(state, matrix) / 4;

	std::copy_n(data, matrix, target);
	data += matrix;
	for (unsigned i = 0; i < 3; i++)
	{
		std::copy_n(data, STACK_DEPTH[i] * 16, &target[matrix + i * 32 * 16]);
		data += STACK_DEPTH[i] * 16;
	}
	std::copy_n(data, STATE_WORDS - matrix - 3 * 32 * 16, &target[matrix + 3 * 32 * 16]);
}

bool impact_ge::read(u32 address, u32 &data) const
{
	state const &s = m_state;

	// matrices, for modelview, projection and texture
	if (address >= 0x3a && address < 0x5a)
		data = std::bit_cast<u32>(s.matrix[(address - 0x3a) >> 4][s.depth[(address - 0x3a) >> 4]][(address - 0x3a) & 15]);
	else if (address >= 0x6a && address < 0x7a)
		data = std::bit_cast<u32>(s.matrix[2][s.depth[2]][address - 0x6a]);
	else if (address >= 0x350 && address < 0x354)
		data = std::bit_cast<u32>(s.raster_color[address & 3]);
	else if (address >= 0x3b9 && address < 0x3bd)
		data = std::bit_cast<u32>(s.query[address - 0x3b9]);
	else
	{
		switch (address)
		{
		case 0x34a: data = std::bit_cast<u32>(s.raster_distance); break;
		case 0x34f: data = std::bit_cast<u32>(s.raster[3]); break;
		case 0x358: // window coordinates have an offset
		case 0x359: data = std::bit_cast<u32>(float(s.raster[address & 1] + 49151.5)); break;
		case 0x35a: data = std::bit_cast<u32>(s.raster[2]); break;
		case 0x35b: data = s.raster_valid ? 4 : 0; break;
		case 0x083: data = 0x924 + s.depth[0] * 16; break;
		case 0x921: data = 0xb24 + s.depth[1] * 16; break;
		case 0x922: data = 0xb44 + s.depth[2] * 16; break;
		case 0x32b: data = s.error; break;
		case 0xbfc: case 0xbfd: case 0xbfe: case 0xbff: data = s.viewport[address - 0xbfc]; break;

		// modes of the raster engine, packed as in its registers
		case 0x285:
			data = (s.polygon_stipple ? 1 : 0) | (s.line_stipple ? 0x20 : 0) | (s.fog_enable ? 0x2'0000 : 0);
			break;
		case 0x287:
			data = (s.dither ? 1 : 0) | (s.stencil_enable ? 0x10 : 0) | (s.alpha_enable ? 0x40 : 0) | ((s.logic_op & 15) << 26);
			break;
		case 0x2c7:
			{
				auto const op = [] (u32 value) -> u32
				{
					switch (value)
					{
					case 0x0000: return 1; // zero
					case 0x1e01: return 2; // replace
					case 0x1e02: return 3; // increment
					case 0x1e03: return 4; // decrement
					case 0x150a: return 5; // invert
					default: return 0; // keep
					}
				};

				data = (s.stencil_func & 7) | (op(s.stencil_op[0]) << 3) | (op(s.stencil_op[1]) << 6) | (op(s.stencil_op[2]) << 9) | (s.stencil_ref << 12);
			}
			break;
		case 0x2c9: data = (s.stencil_compare & 0xff) | ((s.stencil_mask & 0xff) << 8); break;
		case 0x2cb: data = (s.depth_func & 7) | (s.depth_mask ? 0x0fff'fff0 : 0); break;
		case 0x2cd: data = (s.alpha_func & 7) | ((s.alpha_ref & 0xfff) << 3); break;
		case 0x32a: data = s.index_mask; break;

		case 0x55d: case 0x55e: case 0x55f: data = std::bit_cast<u32>(s.scene_ambient[address - 0x55d]); break;
		case 0x56a: data = s.color_material_mode; break;
		case 0x56b: data = s.color_material_face; break;

		case 0xb86: case 0xb87: case 0xb88: case 0xb89: case 0xb8a: case 0xb8b:
			data = BIT(s.clip_enable, address - 0xb86) << 31;
			break;

		case 0xbcd: data = s.fog_mode; break;
		case 0xbce: data = std::bit_cast<u32>(s.fog_density); break;
		case 0xbcf: data = std::bit_cast<u32>(s.fog_start); break;
		case 0xbd0: data = std::bit_cast<u32>(s.fog_end); break;
		case 0xbd1: case 0xbd2: case 0xbd3: case 0xbd4: data = std::bit_cast<u32>(s.fog_color[address - 0xbd1]); break;
		case 0xbe9: case 0xbea: case 0xbeb: case 0xbec: data = std::bit_cast<u32>(s.clear_color[address - 0xbe9]); break;
		case 0xbf1: data = s.clear_depth; break;
		case 0xbf2: data = std::bit_cast<u32>(s.clear_index); break;
		case 0xbf3: data = s.clear_stencil; break;
		case 0xbf6: case 0xbf7: data = s.polygon_mode[address - 0xbf6]; break;
		case 0xbf8: data = s.smooth ? 0x1d01 : 0x1d00; break;
		case 0xbf9: data = s.local_viewer; break;
		case 0xbfa: data = s.two_side; break;
		case 0xc00: data = std::bit_cast<u32>(s.depth_near); break;
		case 0xc01: data = std::bit_cast<u32>(s.depth_far); break;
		case 0xc03: case 0xc04: case 0xc05: case 0xc06: data = s.scissor[address - 0xc03]; break;
		case 0xc07: data = s.scissor_enable; break;
		case 0xc0f: data = 0; break; // line antialiasing
		case 0xc1c: data = std::bit_cast<u32>(s.point_size); break;
		case 0xc1d: data = std::bit_cast<u32>(s.line_width); break;
		case 0xc1e: data = s.cull_face; break;
		case 0xc1f: data = s.front_face; break;
		case 0xc25: data = bitswap<16>(s.line_pattern, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15); break;
		case 0xc26: data = s.line_factor - 1; break;
		case 0xc29: data = s.blend_enable; break;
		case 0xc2a: data = s.blend_src; break;
		case 0xc2b: data = s.blend_dst; break;
		case 0xc2c: data = s.blend_equation; break;
		case 0xc81: data = std::bit_cast<u32>(s.offset_factor); break;
		case 0xc83: data = std::bit_cast<u32>(s.offset_units); break;
		default: return false;
		}
	}

	return true;
}


//**************************************************************************
//  GEOMETRY
//**************************************************************************

void impact_ge::multiply(float const *m, float const *v, float *out)
{
	float r[4];

	for (unsigned i = 0; i < 4; i++)
		r[i] = m[i] * v[0] + m[i + 4] * v[1] + m[i + 8] * v[2] + m[i + 12] * v[3];
	std::copy_n(r, 4, out);
}

float *impact_ge::matrix()
{
	unsigned const stack = (m_state.matrix_mode - 0x1700) % 3;

	m_state.normal_valid = 0;

	return m_state.matrix[stack][m_state.depth[stack]];
}

void impact_ge::matrix_multiply(float const *m)
{
	float *const current = matrix();
	float result[16];

	for (unsigned i = 0; i < 4; i++)
		multiply(current, &m[i * 4], &result[i * 4]);
	std::copy_n(result, 16, current);
}

void impact_ge::apply_color_material()
{
	state &s = m_state;

	for (unsigned i = 0; i < 2; i++)
	{
		if (s.color_material_face != 0x408 && s.color_material_face != 0x404 + i)
			continue;

		material &m = s.materials[i];
		switch (s.color_material_mode)
		{
		case 0x1600: std::copy_n(s.color, 4, m.emission); break;
		case 0x1200: std::copy_n(s.color, 4, m.ambient); break;
		case 0x1201: std::copy_n(s.color, 4, m.diffuse); break;
		case 0x1202: std::copy_n(s.color, 4, m.specular); break;
		case 0x1602:
			std::copy_n(s.color, 4, m.ambient);
			std::copy_n(s.color, 4, m.diffuse);
			break;
		}
	}
}

void impact_ge::shade(vertex &v)
{
	state &s = m_state;

	v.fog = s.fog_enable ? fog_factor(std::abs(v.eye[2])) : 1;

	if (!m_target.format)
	{
		v.color[0][0] = v.color[1][0] = s.index;
		for (unsigned i = 1; i < 4; i++)
			v.color[0][i] = v.color[1][i] = 0;
		return;
	}

	if (!s.lighting)
	{
		for (unsigned i = 0; i < 4; i++)
			v.color[0][i] = v.color[1][i] = std::clamp(s.color[i], 0.0f, 1.0f);
		return;
	}

	if (!s.normal_valid)
	{
		// cofactors, divided by the determinant this is the inverse transpose
		float const *const m = s.matrix[0][s.depth[0]];
		float *const n = s.normal_matrix;

		n[0] = m[5] * m[10] - m[6] * m[9];
		n[1] = m[6] * m[8] - m[4] * m[10];
		n[2] = m[4] * m[9] - m[5] * m[8];
		n[3] = m[2] * m[9] - m[1] * m[10];
		n[4] = m[0] * m[10] - m[2] * m[8];
		n[5] = m[1] * m[8] - m[0] * m[9];
		n[6] = m[1] * m[6] - m[2] * m[5];
		n[7] = m[2] * m[4] - m[0] * m[6];
		n[8] = m[0] * m[5] - m[1] * m[4];

		float const determinant = m[0] * n[0] + m[4] * n[3] + m[8] * n[6];
		if (determinant != 0)
			for (unsigned i = 0; i < 9; i++)
				n[i] /= determinant;
		s.normal_valid = 1;
	}

	float normal[3];
	for (unsigned i = 0; i < 3; i++)
		normal[i] = s.normal_matrix[i * 3] * s.normal[0] + s.normal_matrix[i * 3 + 1] * s.normal[1] + s.normal_matrix[i * 3 + 2] * s.normal[2];
	if (s.normalize)
		::normalize(normal);

	float position[3], view[3] = { 0, 0, 1 };
	float const w = (v.eye[3] != 0) ? 1 / v.eye[3] : 1;
	for (unsigned i = 0; i < 3; i++)
		position[i] = v.eye[i] * w;
	if (s.local_viewer)
	{
		for (unsigned i = 0; i < 3; i++)
			view[i] = -position[i];
		::normalize(view);
	}

	for (unsigned face = 0; face < (s.two_side ? 2 : 1); face++)
	{
		material const &m = s.materials[face];
		float *const c = v.color[face];

		if (face)
			for (float &n : normal)
				n = -n;

		for (unsigned i = 0; i < 3; i++)
			c[i] = m.emission[i] + m.ambient[i] * s.scene_ambient[i];
		for (light const &l : s.lights)
		{
			if (!l.enable)
				continue;

			float direction[3], attenuation = 1;
			if (l.position[3] != 0)
			{
				for (unsigned i = 0; i < 3; i++)
					direction[i] = l.position[i] / l.position[3] - position[i];

				float const distance = std::sqrt(dot(direction, direction));
				float const factor = l.attenuation[0] + l.attenuation[1] * distance + l.attenuation[2] * distance * distance;
				if (factor > 0)
					attenuation = 1 / factor;
			}
			else
				std::copy_n(l.position, 3, direction);
			::normalize(direction);

			if (l.cutoff != 180)
			{
				float const spot = -dot(direction, l.direction);

				if (spot < std::cos(l.cutoff * (std::numbers::pi_v<float> / 180)))
					attenuation = 0;
				else
					attenuation *= std::pow(std::max(spot, 0.0f), l.exponent);
			}

			float const diffuse = std::max(dot(normal, direction), 0.0f);
			float specular = 0;
			if (diffuse > 0)
			{
				float half[3];

				for (unsigned i = 0; i < 3; i++)
					half[i] = direction[i] + view[i];
				::normalize(half);

				float const reflection = std::max(dot(normal, half), 0.0f);
				specular = (m.shininess != 0) ? std::pow(reflection, m.shininess) : 1;
			}

			for (unsigned i = 0; i < 3; i++)
				c[i] += attenuation * (m.ambient[i] * l.ambient[i] + m.diffuse[i] * l.diffuse[i] * diffuse + m.specular[i] * l.specular[i] * specular);
		}
		c[3] = m.diffuse[3];
		for (unsigned i = 0; i < 4; i++)
			c[i] = std::clamp(c[i], 0.0f, 1.0f);
	}
	if (!s.two_side)
		std::copy_n(v.color[0], 4, v.color[1]);
}

void impact_ge::position(float const *p)
{
	state &s = m_state;
	vertex v;

	multiply(s.matrix[0][s.depth[0]], p, v.eye);
	multiply(s.matrix[1][s.depth[1]], v.eye, v.clip);
	v.x = v.y = v.z = 0;
	v.edge = s.edge;
	shade(v);

	vertex_in(v);
}

// assembles the primitives
void impact_ge::vertex_in(vertex const &v)
{
	state &s = m_state;
	vertex *const store = s.vertex_store;

	switch (s.primitive)
	{
	case 0:
		point(v);
		break;
	case 1:
		if (s.vertices & 1)
		{
			s.stipple_phase = 0;
			line(store[0], v, 0);
		}
		else
			store[0] = v;
		break;
	case 2: // loop, the first vertex is used again at the end
	case 3:
		if (s.vertices)
			line(store[0], v, 0);
		else
			store[1] = v;
		store[0] = v;
		break;
	case 4:
		store[s.vertices % 3] = v;
		if (s.vertices % 3 == 2)
			triangle(store[0], store[1], store[2], 2, 7);
		break;
	case 5:
		if (s.vertices >= 2)
		{
			if (s.vertices & 1)
				triangle(store[1], store[0], v, 2, 7);
			else
				triangle(store[0], store[1], v, 2, 7);
		}
		store[0] = store[1];
		store[1] = v;
		if (!s.vertices)
			store[0] = v;
		break;
	case 6:
		if (s.vertices >= 2)
			triangle(store[0], store[1], v, 2, 7);
		store[s.vertices ? 1 : 0] = v;
		break;
	case 7:
		store[s.vertices & 3] = v;
		if ((s.vertices & 3) == 3)
		{
			triangle(store[3], store[0], store[1], 0, 3);
			triangle(store[3], store[1], store[2], 0, 6);
		}
		break;
	case 8:
		if (s.vertices >= 2 && (s.vertices & 1))
		{
			// 0 and 1 are the previous pair, 2 is the first of this one
			triangle(v, store[0], store[1], 0, 6);
			triangle(v, store[2], store[0], 0, 3);
			store[0] = store[2];
			store[1] = v;
		}
		else
			store[(s.vertices < 2) ? s.vertices : 2] = v;
		break;
	case 9:
		if (s.vertices >= 2)
		{
			triangle(store[0], store[1], v, 0, (s.vertices == 2) ? 3 : 2);
			store[2] = v;
		}
		store[s.vertices ? 1 : 0] = v;
		break;
	}
	s.vertices++;
}

void impact_ge::end()
{
	state &s = m_state;

	if (s.primitive == 2 && s.vertices > 2)
		line(s.vertex_store[0], s.vertex_store[1], 0);
	else if (s.primitive == 9 && s.vertices > 2 && s.polygon_mode[0] == 0x1b01)
	{
		// closing edge of an outline
		if (s.vertex_store[1].edge)
			line(s.vertex_store[1], s.vertex_store[0], 0);
	}
	s.primitive = PRIMITIVE_NONE;
}

float impact_ge::clip_distance(vertex const &v, unsigned plane, state const &s)
{
	if (plane < 6)
	{
		float const c = v.clip[plane >> 1];

		return v.clip[3] + (BIT(plane, 0) ? -c : c);
	}

	float const *const p = s.clip_plane[plane - 6];

	return dot(p, v.eye) + p[3] * v.eye[3];
}

impact_ge::vertex impact_ge::mix(vertex const &a, vertex const &b, float t)
{
	vertex r = a;

	for (unsigned i = 0; i < 4; i++)
	{
		r.eye[i] += (b.eye[i] - a.eye[i]) * t;
		r.clip[i] += (b.clip[i] - a.clip[i]) * t;
		for (unsigned j = 0; j < 2; j++)
			r.color[j][i] += (b.color[j][i] - a.color[j][i]) * t;
	}
	r.fog += (b.fog - a.fog) * t;

	return r;
}

void impact_ge::project(vertex &v) const
{
	state const &s = m_state;
	float const w = (v.clip[3] != 0) ? 1 / v.clip[3] : 1;

	v.x = s.viewport[0] + (v.clip[0] * w + 1) * s.viewport[2] * 0.5f;
	v.y = s.viewport[1] + (v.clip[1] * w + 1) * s.viewport[3] * 0.5f;

	// window coordinates have a limited precision, that hides the rounding
	// errors of points placed on the edge of a pixel
	v.x = std::floor(v.x * 256 + 0.5f) / 256;
	v.y = std::floor(v.y * 256 + 0.5f) / 256;
	v.z = ((v.clip[2] * w) * (s.depth_far - s.depth_near) + s.depth_far + s.depth_near) * 0.5f;
}

void impact_ge::point(vertex const &v)
{
	state const &s = m_state;

	for (unsigned i = 0; i < 12; i++)
		if ((i < 6 || BIT(s.clip_enable, i - 6)) && clip_distance(v, i, s) < 0)
			return;

	vertex p = v;
	project(p);

	int const size = std::max(int(s.point_size + 0.5f), 1);
	int const x = std::floor(p.x - (size - 1) * 0.5f), y = std::floor(p.y - (size - 1) * 0.5f);
	for (int j = 0; j < size; j++)
		for (int i = 0; i < size; i++)
			fragment(x + i, y + j, p.z, p.color[0], p.fog);
}

void impact_ge::line(vertex const &a, vertex const &b, unsigned face)
{
	state &s = m_state;
	float t0 = 0, t1 = 1;

	for (unsigned i = 0; i < 12; i++)
	{
		if (i >= 6 && !BIT(s.clip_enable, i - 6))
			continue;

		float const da = clip_distance(a, i, s), db = clip_distance(b, i, s);
		if (da < 0 && db < 0)
			return;
		if (da < 0)
			t0 = std::max(t0, da / (da - db));
		else if (db < 0)
			t1 = std::min(t1, da / (da - db));
	}
	if (t0 > t1)
		return;

	vertex p = (t0 > 0) ? mix(a, b, t0) : a, q = (t1 < 1) ? mix(a, b, t1) : b;
	project(p);
	project(q);

	float const *const flat = s.smooth ? nullptr : b.color[face];
	float const dx = q.x - p.x, dy = q.y - p.y;
	bool const steep = std::abs(dy) > std::abs(dx);
	int const start = std::floor(steep ? p.y : p.x), stop = std::floor(steep ? q.y : q.x);
	int const count = std::abs(stop - start), step = (stop < start) ? -1 : 1;
	float const length = steep ? dy : dx;
	int const width = std::max(int(s.line_width + 0.5f), 1);

	// the last pixel belongs to the next line
	for (int i = 0; i < count; i++)
	{
		if (s.line_stipple)
		{
			unsigned const bit = unsigned(s.stipple_phase / (s.line_factor + 1)) & 15;

			s.stipple_phase += 1;
			if (!BIT(s.line_pattern, 15 - bit))
				continue;
		}

		int const major = start + i * step;
		float const t = std::clamp((major + 0.5f - (steep ? p.y : p.x)) / length, 0.0f, 1.0f);
		float const minor = steep ? p.x + dx * t : p.y + dy * t;
		float const z = p.z + (q.z - p.z) * t;
		float const fog = p.fog + (q.fog - p.fog) * t;
		float color[4];

		for (unsigned j = 0; j < 4; j++)
			color[j] = flat ? flat[j] : p.color[face][j] + (q.color[face][j] - p.color[face][j]) * t;

		int const first = std::floor(minor - (width - 1) * 0.5f);
		for (int j = first; j < first + width; j++)
			fragment(steep ? j : major, steep ? major : j, z, color, fog);
	}
}

// edges are numbered by their first vertex
void impact_ge::triangle(vertex const &a, vertex const &b, vertex const &c, unsigned provoking, u32 edges)
{
	state const &s = m_state;
	vertex list[2][16];
	unsigned count = 3, which = 0;
	vertex const flat = (provoking == 0) ? a : (provoking == 1) ? b : c;

	list[0][0] = a;
	list[0][1] = b;
	list[0][2] = c;
	for (unsigned i = 0; i < 3; i++)
		if (!BIT(edges, i))
			list[0][i].edge = 0;

	for (unsigned plane = 0; plane < 12; plane++)
	{
		if (plane >= 6 && !BIT(s.clip_enable, plane - 6))
			continue;

		vertex const *const in = list[which];
		float distance[16];
		bool outside = false;

		for (unsigned i = 0; i < count; i++)
		{
			distance[i] = clip_distance(in[i], plane, s);
			outside |= distance[i] < 0;
		}
		if (!outside)
			continue;

		vertex *const out = list[which ^ 1];
		unsigned n = 0;
		for (unsigned i = 0; i < count; i++)
		{
			unsigned const j = (i + 1 == count) ? 0 : i + 1;

			if (distance[i] >= 0)
				out[n++] = in[i];
			if ((distance[i] >= 0) != (distance[j] >= 0))
			{
				// always from the inside, so that shared edges match
				if (distance[i] >= 0)
				{
					out[n] = mix(in[i], in[j], distance[i] / (distance[i] - distance[j]));
					out[n].edge = 0;
				}
				else
				{
					out[n] = mix(in[j], in[i], distance[j] / (distance[j] - distance[i]));
					out[n].edge = in[i].edge;
				}
				n++;
			}
		}
		count = n;
		which ^= 1;
		if (count < 3)
			return;
	}

	vertex *const v = list[which];
	float area = 0;
	for (unsigned i = 0; i < count; i++)
		project(v[i]);
	for (unsigned i = 0; i < count; i++)
	{
		unsigned const j = (i + 1 == count) ? 0 : i + 1;

		area += v[i].x * v[j].y - v[j].x * v[i].y;
	}
	if (area == 0)
		return;

	unsigned const face = ((area > 0) != (s.front_face == 0x901)) ? 1 : 0;
	if (s.cull && (s.cull_face == 0x408 || s.cull_face == 0x404 + face))
		return;

	if (s.polygon_mode[face] == 0x1b00)
	{
		for (unsigned i = 0; i < count; i++)
			if (v[i].edge)
				point(v[i]);
	}
	else if (s.polygon_mode[face] == 0x1b01)
	{
		for (unsigned i = 0; i < count; i++)
			if (v[i].edge)
				line(v[i], v[(i + 1 == count) ? 0 : i + 1], face);
	}
	else
	{
		for (unsigned i = 2; i < count; i++)
			fill(v[0], v[i - 1], v[i], face, s.smooth ? nullptr : &flat, 0);
	}
}


//**************************************************************************
//  FRAGMENTS
//**************************************************************************

// visible area in window coordinates
void impact_ge::update_bounds()
{
	state const &s = m_state;

	m_x0 = m_target.left - m_target.origin_x;
	m_x1 = m_target.right - m_target.origin_x;
	m_y0 = m_target.origin_y - m_target.bottom;
	m_y1 = m_target.origin_y - m_target.top;
	if (s.scissor_enable)
	{
		m_x0 = std::max<int>(m_x0, s.scissor[0]);
		m_x1 = std::min<int>(m_x1, s.scissor[0] + s.scissor[1]);
		m_y0 = std::max<int>(m_y0, s.scissor[2]);
		m_y1 = std::min<int>(m_y1, s.scissor[2] + s.scissor[3]);
	}
}

void impact_ge::fill(vertex const &a, vertex const &b, vertex const &c, unsigned face, vertex const *flat, float offset)
{
	state const &s = m_state;

	// 8 bits of subpixel precision
	s64 const ax = std::lround(a.x * 256), ay = std::lround(a.y * 256);
	s64 const bx = std::lround(b.x * 256), by = std::lround(b.y * 256);
	s64 const cx = std::lround(c.x * 256), cy = std::lround(c.y * 256);
	s64 area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
	if (!area)
		return;

	s64 const sign = (area < 0) ? -1 : 1;
	area *= sign;

	int const x0 = std::max<int>(m_x0, std::min({ ax, bx, cx }) >> 8);
	int const x1 = std::min<int>(m_x1, std::max({ ax, bx, cx }) >> 8);
	int const y0 = std::max<int>(m_y0, std::min({ ay, by, cy }) >> 8);
	int const y1 = std::min<int>(m_y1, std::max({ ay, by, cy }) >> 8);

	// edge functions, each one is the weight of the opposite vertex
	s64 const px[3] = { bx, cx, ax }, py[3] = { by, cy, ay };
	s64 const qx[3] = { cx, ax, bx }, qy[3] = { cy, ay, by };
	s64 step_x[3], step_y[3], row[3];
	for (unsigned i = 0; i < 3; i++)
	{
		s64 const dx = (qx[i] - px[i]) * sign, dy = (qy[i] - py[i]) * sign;

		step_x[i] = -dy * 256;
		step_y[i] = dx * 256;
		row[i] = dx * (s64(y0) * 256 + 128 - py[i]) - dy * (s64(x0) * 256 + 128 - px[i]);
		// pixels on an edge belong to only one of the triangles that share it
		if (!(dy < 0 || (dy == 0 && dx < 0)))
			row[i]--;
	}

	double const scale = 1.0 / area;
	double const zx = (double(b.z) - a.z) * (step_x[1] * scale) + (double(c.z) - a.z) * (step_x[2] * scale);
	double const zy = (double(b.z) - a.z) * (step_y[1] * scale) + (double(c.z) - a.z) * (step_y[2] * scale);
	if (BIT(s.offset_enable, 0))
		offset += std::max(std::abs(zx), std::abs(zy)) * s.offset_factor + s.offset_units / 0xff'ffff;

	float const *const color[3] = { a.color[face], b.color[face], c.color[face] };
	for (int y = y0; y <= y1; y++)
	{
		s64 e[3] = { row[0], row[1], row[2] };

		// skip to the span
		s64 skip = 0, last = x1 - x0;
		for (unsigned i = 0; i < 3; i++)
		{
			if (step_x[i] > 0)
			{
				if (e[i] < 0)
					skip = std::max(skip, (-e[i] + step_x[i] - 1) / step_x[i]);
			}
			else if (e[i] < 0)
				last = -1;
			else if (step_x[i] < 0)
				last = std::min(last, e[i] / -step_x[i]);
		}

		for (s64 x = skip; x <= last; x++)
		{
			float const wb = (e[1] + step_x[1] * x) * scale, wc = (e[2] + step_x[2] * x) * scale;
			float value[4];

			if (flat)
				std::copy_n(flat->color[face], 4, value);
			else
				for (unsigned i = 0; i < 4; i++)
					value[i] = color[0][i] + (color[1][i] - color[0][i]) * wb + (color[2][i] - color[0][i]) * wc;

			if (s.polygon_stipple)
			{
				// the pattern starts at the bottom left of the window
				if (!BIT(s.polygon_pattern[y & 31], ~(x0 + x) & 31))
					continue;
			}

			fragment(x0 + x, y, a.z + (b.z - a.z) * wb + (c.z - a.z) * wc + offset, value, a.fog + (b.fog - a.fog) * wb + (c.fog - a.fog) * wc);
		}

		for (unsigned i = 0; i < 3; i++)
			row[i] += step_y[i];
	}
}

float impact_ge::fog_factor(float distance) const
{
	state const &s = m_state;
	float factor;

	switch (s.fog_mode)
	{
	case 0x2601:
		factor = (s.fog_end != s.fog_start) ? (s.fog_end - distance) / (s.fog_end - s.fog_start) : 1;
		break;
	case 0x801:
		factor = std::exp(-s.fog_density * distance * s.fog_density * distance);
		break;
	default:
		factor = std::exp(-s.fog_density * distance);
		break;
	}

	return std::clamp(factor, 0.0f, 1.0f);
}

u32 impact_ge::write_mask() const
{
	u32 const select = m_state.draw_buffer[m_target.visible];
	u32 mask;

	// single buffered windows use a different set of bits
	if (!m_target.mask[1])
		mask = select ? ~0U : 0;
	else
		mask = (BIT(select, 0) ? m_target.mask[0] : 0) | (BIT(select, 1) ? m_target.mask[1] : 0);

	if (!m_target.format)
		return mask & (m_state.index_mask | m_state.index_mask << 12);

	// planes of each component
	u32 enable = 0;
	for (unsigned i = 0; i < 4; i++)
	{
		if (!BIT(m_state.color_mask, i))
			continue;

		switch (m_target.format)
		{
		case 5: enable |= (i == 3) ? 0xff00'0000 : 0x00f00f << (i * 4); break;
		case 7: enable |= (i == 3) ? 0xc000'0000 : 0x000f'801f << (i * 5); break;
		default: enable |= 0xffU << (i * 8); break;
		}
	}

	return mask & enable;
}

u32 impact_ge::pack(float const *color, int x, int y) const
{
	// ordered dither
	static constexpr u8 pattern[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
	float const dither = m_state.dither ? (pattern[y & 3][x & 3] + 0.5f) / 16 : 0.5f;

	auto const component =
		[dither] (float value, float limit)
		{
			return u32(std::min(value * limit + dither, limit));
		};

	switch (m_target.format)
	{
	case 0: // colour index
		{
			u32 const value = u32(std::max(color[0], 0.0f) + 0.5f) & 0xfff;

			return value | value << 12;
		}
	case 5:
		{
			u32 const value = component(color[0], 15) | component(color[1], 15) << 4 | component(color[2], 15) << 8;
			u32 const alpha = component(color[3], 15);

			return value | value << 12 | alpha << 24 | alpha << 28;
		}
	case 7:
		{
			u32 const value = component(color[0], 31) | component(color[1], 31) << 5 | component(color[2], 31) << 10;

			return value | value << 15 | ((color[3] >= 0.5f) ? 0xc000'0000 : 0);
		}
	default:
		return u32(color[0] * 255 + 0.5f) | u32(color[1] * 255 + 0.5f) << 8 | u32(color[2] * 255 + 0.5f) << 16 | u32(color[3] * 255 + 0.5f) << 24;
	}
}

void impact_ge::unpack_pixel(u32 pixel, float *color) const
{
	// the buffer that is not displayed, unless only the displayed one is drawn
	u32 const select = m_state.draw_buffer[m_target.visible];
	bool const second = m_target.mask[1] && !BIT(select, 0);

	switch (m_target.format)
	{
	case 5:
		if (second)
			pixel = (pixel >> 12 & 0xfff) | (pixel >> 4 & 0x0f00'0000);
		for (unsigned i = 0; i < 3; i++)
			color[i] = (pixel >> (i * 4) & 15) / 15.0f;
		color[3] = (pixel >> 24 & 15) / 15.0f;
		break;
	case 7:
		color[3] = BIT(pixel, second ? 31 : 30);
		if (second)
			pixel >>= 15;
		for (unsigned i = 0; i < 3; i++)
			color[i] = (pixel >> (i * 5) & 31) / 31.0f;
		break;
	default:
		for (unsigned i = 0; i < 4; i++)
			color[i] = (pixel >> (i * 8) & 255) / 255.0f;
		break;
	}
}

// checks if another window covers a pixel, that is given in frame buffer coordinates
bool impact_ge::target::hidden(int x, int y) const
{
	for (unsigned i = 0; i < clips; i++)
	{
		auto const &c = clip[i];

		if (x >= c.left && x <= c.right && y >= c.top && y <= c.bottom)
			return true;
	}

	return id && (id[y * pitch + x] & id_mask) != id_value;
}

void impact_ge::fragment(int x, int y, float z, float const *source, float fog)
{
	state const &s = m_state;

	if (x < m_x0 || x > m_x1 || y < m_y0 || y > m_y1)
		return;
	if ((m_target.clips || m_target.id) && m_target.hidden(m_target.origin_x + x, m_target.origin_y - y))
		return;

	unsigned const offset = (m_target.origin_y - y) * m_target.pitch + m_target.origin_x + x;
	float color[4];

	if (m_target.format)
	{
		for (unsigned i = 0; i < 4; i++)
			color[i] = std::clamp(source[i], 0.0f, 1.0f);
		if (s.fog_enable)
			for (unsigned i = 0; i < 3; i++)
				color[i] = s.fog_color[i] + (color[i] - s.fog_color[i]) * fog;
		if (s.alpha_enable && !compare<s32>(s.alpha_func, color[3] * 4095 + 0.5f, s.alpha_ref))
			return;
	}
	else
		std::copy_n(source, 4, color);

	// stencil and depth tests
	if (s.stencil_enable || s.depth_enable)
	{
		u32 &memory = m_target.depth[offset];
		u32 const depth = std::clamp<double>(double(z) * 0xff'ffff + 0.5, 0, 0xff'ffff);
		u32 const stencil = memory >> 24;
		unsigned op = 3;

		if (s.stencil_enable && !compare<u32>(s.stencil_func, s.stencil_ref & s.stencil_compare, stencil & s.stencil_compare))
			op = 0;
		else if (s.depth_enable && !compare<u32>(s.depth_func, depth, memory & 0xff'ffff))
			op = 1;
		else
			op = 2;

		if (s.stencil_enable)
		{
			u32 value = stencil;

			switch (s.stencil_op[op])
			{
			case 0: break;
			case 1: value = 0; break;
			case 2: value = s.stencil_ref; break;
			case 3: value = std::min<u32>(value + 1, 255); break;
			case 4: value = value ? value - 1 : 0; break;
			case 5: value = ~value & 0xff; break;
			}
			memory = (memory & 0xff'ffff) | ((value & s.stencil_mask) | (stencil & ~s.stencil_mask)) << 24;
		}
		if (op != 2)
			return;
		if (s.depth_enable && s.depth_mask)
			memory = (memory & 0xff00'0000) | depth;
	}

	u32 &memory = m_target.color[offset];
	if (s.blend_enable && m_target.format)
	{
		float destination[4], factor[2][4];

		unpack_pixel(memory, destination);
		for (unsigned i = 0; i < 2; i++)
		{
			u32 const func = i ? s.blend_dst : s.blend_src;

			for (unsigned j = 0; j < 4; j++)
			{
				float value = 1;

				switch (func)
				{
				case 0x000: value = 0; break;
				case 0x001: break;
				case 0x300: value = color[j]; break;
				case 0x301: value = 1 - color[j]; break;
				case 0x302: value = color[3]; break;
				case 0x303: value = 1 - color[3]; break;
				case 0x304: value = destination[3]; break;
				case 0x305: value = 1 - destination[3]; break;
				case 0x306: value = destination[j]; break;
				case 0x307: value = 1 - destination[j]; break;
				case 0x308: value = (j < 3) ? std::min(color[3], 1 - destination[3]) : 1; break;
				case 0x8001: value = s.blend_color[j]; break;
				case 0x8002: value = 1 - s.blend_color[j]; break;
				case 0x8003: value = s.blend_color[3]; break;
				case 0x8004: value = 1 - s.blend_color[3]; break;
				}
				factor[i][j] = value;
			}
		}
		for (unsigned i = 0; i < 4; i++)
		{
			float const a = color[i] * factor[0][i], b = destination[i] * factor[1][i];

			switch (s.blend_equation)
			{
			case 0x8007: color[i] = std::min(color[i], destination[i]); break;
			case 0x8008: color[i] = std::max(color[i], destination[i]); break;
			case 0x800a: color[i] = a - b; break;
			case 0x800b: color[i] = b - a; break;
			default: color[i] = a + b; break;
			}
			color[i] = std::clamp(color[i], 0.0f, 1.0f);
		}
	}

	u32 const old = memory, mask = m_mask;
	u32 value = pack(color, x, y);
	if (s.logic_enable)
	{
		switch (s.logic_op)
		{
		case 0x0: value = 0; break;
		case 0x1: value &= old; break;
		case 0x2: value &= ~old; break;
		case 0x3: break;
		case 0x4: value = ~value & old; break;
		case 0x5: value = old; break;
		case 0x6: value ^= old; break;
		case 0x7: value |= old; break;
		case 0x8: value = ~(value | old); break;
		case 0x9: value = ~(value ^ old); break;
		case 0xa: value = ~old; break;
		case 0xb: value |= ~old; break;
		case 0xc: value = ~value; break;
		case 0xd: value = ~value | old; break;
		case 0xe: value = ~(value & old); break;
		case 0xf: value = ~0U; break;
		}
	}
	memory = (value & mask) | (old & ~mask);
}

void impact_ge::bitmap(unsigned index, u32 data, unsigned skip)
{
	state const &s = m_state;
	unsigned const pitch = (s.bitmap_width + 7) >> 3;

	if (!pitch)
		return;

	for (unsigned i = 0; i < 4; i++)
	{
		int const offset = index * 4 + i - skip;
		u8 const pattern = data >> (24 - i * 8);

		if (offset < 0 || !pattern || offset / pitch >= s.bitmap_height)
			continue;

		unsigned const column = (offset % pitch) * 8;
		for (unsigned bit = 0; bit < 8 && column + bit < s.bitmap_width; bit++)
			if (BIT(pattern, 7 - bit))
				fragment(s.bitmap_x + column + bit, s.bitmap_y + offset / pitch, s.raster[2], s.raster_color, s.raster_fog);
	}
}

void impact_ge::clear(bool color, bool depth, bool stencil)
{
	state const &s = m_state;

	float value[4];
	for (unsigned i = 0; i < 4; i++)
		value[i] = m_target.format ? std::clamp(s.clear_color[i], 0.0f, 1.0f) : s.clear_index;

	u32 const color_mask = color ? m_mask : 0;
	u32 const depth_mask = (depth && s.depth_mask ? 0xff'ffff : 0) | (stencil ? s.stencil_mask << 24 : 0);
	u32 const depth_value = (s.clear_stencil << 24 | s.clear_depth) & depth_mask;
	bool const covered = m_target.clips || m_target.id;
	for (int y = m_y0; y <= m_y1; y++)
	{
		unsigned const row = (m_target.origin_y - y) * m_target.pitch + m_target.origin_x;

		for (int x = m_x0; x <= m_x1; x++)
		{
			if (covered && m_target.hidden(m_target.origin_x + x, m_target.origin_y - y))
				continue;
			if (color_mask)
			{
				u32 &memory = m_target.color[row + x];
				memory = (pack(value, x, y) & color_mask) | (memory & ~color_mask);
			}
			if (depth_mask)
			{
				u32 &memory = m_target.depth[row + x];
				memory = depth_value | (memory & ~depth_mask);
			}
		}
	}
}
