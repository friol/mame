// license:BSD-3-Clause
// copyright-holders:friol
#ifndef MAME_SGI_IMPACT_GE_H
#define MAME_SGI_IMPACT_GE_H

#pragma once

// Geometry engine and fragment pipeline of the SGI Impact boards, emulated at
// the level of the OpenGL commands that the host sends.
class impact_ge
{
public:
	// where and how the fragments are written
	struct target
	{
		u32 *color;     // frame buffer
		u32 *depth;     // 24 bit depth and 8 bit stencil
		unsigned pitch;
		int origin_x;   // first column and bottom row of the window
		int origin_y;
		int left;       // visible part of the window in frame buffer coordinates
		int right;
		int top;
		int bottom;
		u32 mask[2];    // planes of both buffers
		unsigned format; // as in the video back end: 4, 5, 7 or 8, or zero for colour index
		unsigned visible; // buffer that is being displayed

		// areas covered by other windows
		struct { int left, right, top, bottom; } clip[4];
		unsigned clips;
		u32 const *id;    // identifiers of the visible windows, checked when present
		u32 id_mask;
		u32 id_value;

		bool hidden(int x, int y) const;
	};

	// every member is 32 bits wide, so that the state can be saved as an array
	struct light
	{
		float ambient[4], diffuse[4], specular[4], position[4];
		float direction[4];
		float exponent, cutoff, attenuation[3];
		u32 enable;
	};
	struct material
	{
		float ambient[4], diffuse[4], specular[4], emission[4];
		float shininess;
	};
	struct vertex
	{
		float eye[4], clip[4];
		float color[2][4]; // front and back
		float x, y, z;     // window coordinates
		float fog;
		u32 edge;
	};
	struct state
	{
		float color[4], normal[4], texcoord[4], index;
		u32 edge;

		u32 matrix_mode;
		u32 depth[3]; // matrix stacks: modelview, projection and texture
		float matrix[3][32][16];
		float normal_matrix[9];
		u32 normal_valid;

		u32 lighting, two_side, local_viewer, normalize;
		float scene_ambient[4];
		light lights[8];
		material materials[2];
		u32 color_material, color_material_face, color_material_mode;

		u32 clip_enable;
		float clip_plane[6][4];

		s32 viewport[4];
		float depth_near, depth_far;

		u32 primitive; // none when larger than a polygon
		u32 vertices, parity;
		vertex vertex_store[4];
		float stipple_phase;

		u32 smooth, front_face, cull, cull_face, polygon_mode[2];
		float point_size, line_width;
		u32 line_stipple, line_factor, line_pattern;
		u32 polygon_stipple, polygon_pattern[32];
		u32 offset_enable;
		float offset_factor, offset_units;

		u32 scissor_enable;
		s32 scissor[4];
		u32 alpha_enable, alpha_func, alpha_ref;
		u32 stencil_enable, stencil_func, stencil_ref, stencil_compare, stencil_mask;
		u32 stencil_op[3];
		u32 depth_enable, depth_func, depth_mask;
		u32 blend_enable, blend_src, blend_dst, blend_equation;
		float blend_color[4];
		u32 logic_enable, logic_op;
		u32 dither, color_mask, index_mask;
		u32 draw_buffer[3];

		u32 fog_enable, fog_mode;
		float fog_color[4], fog_density, fog_start, fog_end;

		float clear_color[4], clear_index;
		u32 clear_depth, clear_stencil;

		float raster[4], raster_color[4], raster_fog;
		float raster_distance;
		u32 raster_valid;
		s32 bitmap_x, bitmap_y;
		u32 bitmap_width, bitmap_height;
		float query[4];
		u32 error;
	};

	static constexpr unsigned STATE_WORDS = sizeof(state) / 4;

	// limits of the matrix stacks; the unused part is left out of a saved context
	static constexpr unsigned STACK_DEPTH[3] = { 32, 4, 8 };
	static constexpr unsigned SAVE_WORDS = STATE_WORDS - (32 * 3 - 32 - 4 - 8) * 16;

	// copies the state to or from the memory of a context
	void save(u32 *data) const;
	void load(u32 const *data);

	impact_ge() { reset(m_state); }

	static void reset(state &s);
	state &get_state() { return m_state; }

	// returns false when the command is not known
	bool command(target const &t, u32 command, u32 header, unsigned count, u32 const *data);

	// data of a bitmap, that follows its command
	void bitmap(unsigned index, u32 data, unsigned skip);

	// values that the host can read back from the memory of the microcode
	bool read(u32 address, u32 &data) const;
	u32 current(unsigned which, bool index) const;

private:
	static constexpr unsigned PRIMITIVE_NONE = 10;

	static unsigned unpack(u32 header, unsigned count, u32 const *data, float (&v)[4]);
	static void multiply(float const *m, float const *v, float *out);
	float *matrix();
	void matrix_multiply(float const *m);

	void position(float const *v);
	void shade(vertex &v);
	void apply_color_material();
	void vertex_in(vertex const &v);
	void end();
	void project(vertex &v) const;
	static float clip_distance(vertex const &v, unsigned plane, state const &s);
	static vertex mix(vertex const &a, vertex const &b, float t);

	void point(vertex const &v);
	void line(vertex const &a, vertex const &b, unsigned face);
	void triangle(vertex const &a, vertex const &b, vertex const &c, unsigned provoking, u32 edges);
	void fill(vertex const &a, vertex const &b, vertex const &c, unsigned face, vertex const *flat, float offset);

	void update_bounds();
	void fragment(int x, int y, float z, float const *color, float fog);
	void clear(bool color, bool depth, bool stencil);
	u32 write_mask() const;
	u32 pack(float const *color, int x, int y) const;
	void unpack_pixel(u32 pixel, float *color) const;
	float fog_factor(float distance) const;

	state m_state;
	target m_target;

	// drawable area in window coordinates, and planes that are written
	int m_x0, m_y0, m_x1, m_y1;
	u32 m_mask;
};

#endif // MAME_SGI_IMPACT_GE_H
