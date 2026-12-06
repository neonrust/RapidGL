#pragma once

#include <format>
#include <type_traits>

namespace RGL
{

// format any class type via reflection:  std::print("{}", RGL::Reflect{ value });
//  ->  "TypeName{ a: 1, b: 2 }"
//    (members w/o formatter are recursed into)
template<typename T> requires std::is_class_v<T>
struct Reflect
{
	const T &value;
};

} // RGL


#if defined(Q_CREATOR_RUN) && !defined(__cpp_impl_reflection)

// Placeholder for clangd bundled with Qt creator, as it doesn't support reflection (yet)
template<typename T>
struct std::formatter<RGL::Reflect<T>, char>
{
	constexpr auto parse(std::format_parse_context &ctx) { return ctx.begin(); }

	template<typename FormatContext>
	auto format(const RGL::Reflect<T> &, FormatContext &ctx) const { return ctx.out(); }
};

#else  // format using reflection

#ifndef __cpp_impl_reflection
#error "Requires reflection to be enabled (-freflection compiler option)"
#endif

#include <meta>
#include <optional>
#include <string>
#include <string_view>

namespace RGL
{

namespace detail
{

// unqualified type name; template specializations as e.g. "Vec3Component<VelocityTag>"
consteval std::string_view short_type_name(std::meta::info type)
{
	if(std::meta::has_identifier(type))
		return std::meta::identifier_of(type);
	if(not std::meta::has_template_arguments(type))
		return std::meta::display_string_of(type);  // e.g. "float"

	// NOTE: a local copy; looping directly over the temporary fails in gcc 16 for nested template args
	//   ("accessing <anonymous> outside its lifetime")
	const auto args = std::meta::template_arguments_of(type);

	std::string name { std::meta::identifier_of(std::meta::template_of(type)) };
	name += '<';
	bool first = true;
	for(const auto arg: args)
	{
		if(not first)
			name += ", ";
		first = false;
		name += std::meta::is_type(arg) ? short_type_name(arg) : std::meta::display_string_of(arg);
	}
	name += '>';
	return std::define_static_string(name);
}

// "has a formatter" (std::formattable is stricter: also requires format() to accept any context type)
template<typename V>
constexpr bool has_formatter = std::is_default_constructible_v<std::formatter<V, char>>;

template<typename V>
constexpr bool is_optional = std::meta::has_template_arguments(^^V) and std::meta::template_of(^^V) == ^^std::optional;

template<typename V, typename OutIt>
OutIt format_value(OutIt out, const V &value)
{
	if constexpr (has_formatter<V>)
		return std::format_to(out, "{}", value);
	else if constexpr (is_optional<V>)  // no std::formatter for it (yet)
		return value.has_value() ? format_value(out, value.value()) : std::format_to(out, "nullopt");
	else
		return std::format_to(out, "{}", RGL::Reflect{ value });
}

} // detail

} // RGL

template<typename T>
struct std::formatter<RGL::Reflect<T>, char>
{
	constexpr auto parse(std::format_parse_context &ctx)
	{
		return ctx.begin(); // accept no format specifiers
	}

	template<typename FormatContext>
	auto format(const RGL::Reflect<T> &wrapped, FormatContext &ctx) const
	{
		const auto &obj = wrapped.value;
		auto out = std::format_to(ctx.out(), "{}{{", RGL::detail::short_type_name(^^T));

		constexpr auto access = std::meta::access_context::current();
		bool first = true;

		template for (constexpr auto member: std::define_static_array(std::meta::nonstatic_data_members_of(^^T, access)))
		{
			using MemberT = [:std::meta::remove_cvref(std::meta::type_of(member)):];
			if constexpr (RGL::detail::is_optional<MemberT>)
			{
				if(not obj.[:member:].has_value())  // skip unset optionals entirely
					continue;
			}

			out = std::format_to(out, "{}{}: ", first ? " " : ", ", std::meta::identifier_of(member));
			out = RGL::detail::format_value(out, obj.[:member:]);
			first = false;
		}

		return std::format_to(out, "{}}}", first ? "" : " ");  // "Name{ a: 1, b: 2 }", or "Name{}" if no members
	}
};

#endif  // reflection formatting
