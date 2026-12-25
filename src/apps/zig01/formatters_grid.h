#pragma once

#include <format>

#include "grid_pos.h"

template<>
struct std::formatter<GridPos>
{
	std::formatter<decltype(GridPos::x)> elem_fmt;

	constexpr auto parse(std::format_parse_context& ctx)
	{
		return elem_fmt.parse(ctx);
	}

		   // templated context: makes it std::formattable (e.g. needed for formatting a range of vectors)
	template<typename FormatContext>
	auto format(const GridPos &p, FormatContext& ctx) const
	{
		auto out_iter = ctx.out();

		*out_iter++ = '<';
		out_iter = elem_fmt.format(p.x, ctx);
		*out_iter++ = ',';
		out_iter = elem_fmt.format(p.y, ctx);
		*out_iter++ = ',';
		out_iter = elem_fmt.format(p.z, ctx);
		*out_iter++ = '>';

		return out_iter;
	}
};
