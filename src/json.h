#pragma once
#include <string>
#include <utility>
#include <vector>

namespace app
{
	// Just enough JSON to read an API's answer: a tree, and lookups that give a null value rather than fail, so a field
	// the server dropped or renamed leaves an empty string on screen instead of a crash.
	class Json
	{
	public:
		enum Type { Null, Bool, Number, String, Array, Object };
		Type type = Null;
		bool boolean = false;
		double number = 0;
		std::string string;
		std::vector<Json> items;
		std::vector<std::pair<std::string, Json>> fields;

		// a Null value (and *ok false) where the text isn't JSON
		static Json parse(const std::string& text, bool* ok = nullptr);
		static std::string quote(const std::string& s);	// "..." with everything escaped that must be

		const Json& operator[](const char* key) const;
		const std::string& str() const { return string; }
		long long integer() const { return type == Number ? (long long)number : 0; }
		explicit operator bool() const { return type != Null; }
	};
}
