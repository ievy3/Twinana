#include "json.h"
#include <cstdlib>
#include <cstring>

namespace app
{
	namespace
	{
		struct Parser
		{
			const char* p;
			const char* end;
			bool ok = true;

			void space() { while (p < end && (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r')) p++; }
			bool word(const char* w)
			{
				size_t n = strlen(w);
				if ((size_t)(end - p) < n || memcmp(p, w, n)) return ok = false;
				p += n;
				return true;
			}
			int hex4()
			{
				if (end - p < 4) { ok = false; return 0; }
				int v = 0;
				for (int i = 0; i < 4; i++)
				{
					char c = *p++;
					int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
					if (d < 0) { ok = false; return 0; }
					v = v * 16 + d;
				}
				return v;
			}
			static void utf8(std::string& s, unsigned c)
			{
				if (c < 0x80) s += (char)c;
				else if (c < 0x800) { s += (char)(0xC0 | c >> 6); s += (char)(0x80 | (c & 63)); }
				else if (c < 0x10000) { s += (char)(0xE0 | c >> 12); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
				else { s += (char)(0xF0 | c >> 18); s += (char)(0x80 | (c >> 12 & 63)); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
			}
			std::string text()
			{
				std::string s;
				p++;	// the opening quote
				while (p < end && *p != '"')
				{
					if (*p != '\\') { s += *p++; continue; }
					if (++p >= end) break;
					char c = *p++;
					switch (c)
					{
					case 'n': s += '\n'; break;
					case 't': s += '\t'; break;
					case 'r': s += '\r'; break;
					case 'b': s += '\b'; break;
					case 'f': s += '\f'; break;
					case 'u':
					{
						unsigned u = hex4();
						if (u >= 0xD800 && u < 0xDC00 && end - p >= 6 && p[0] == '\\' && p[1] == 'u')
						{
							p += 2;
							unsigned lo = hex4();
							u = lo >= 0xDC00 && lo < 0xE000 ? 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00) : 0xFFFD;
						}
						else if (u >= 0xD800 && u < 0xE000) u = 0xFFFD;
						utf8(s, u);
						break;
					}
					default: s += c;
					}
				}
				if (p >= end) ok = false;
				else p++;
				return s;
			}
			Json value(int depth)
			{
				Json v;
				space();
				if (p >= end || depth > 64) { ok = false; return v; }
				if (*p == '{')
				{
					v.type = Json::Object;
					p++;
					space();
					if (p < end && *p == '}') { p++; return v; }
					while (ok)
					{
						space();
						if (p >= end || *p != '"') { ok = false; break; }
						std::string k = text();
						space();
						if (p >= end || *p++ != ':') { ok = false; break; }
						v.fields.emplace_back(std::move(k), value(depth + 1));
						space();
						if (p < end && *p == ',') { p++; continue; }
						if (p < end && *p == '}') { p++; break; }
						ok = false;
					}
				}
				else if (*p == '[')
				{
					v.type = Json::Array;
					p++;
					space();
					if (p < end && *p == ']') { p++; return v; }
					while (ok)
					{
						v.items.push_back(value(depth + 1));
						space();
						if (p < end && *p == ',') { p++; continue; }
						if (p < end && *p == ']') { p++; break; }
						ok = false;
					}
				}
				else if (*p == '"') { v.type = Json::String; v.string = text(); }
				else if (*p == 't') { if (word("true")) { v.type = Json::Bool; v.boolean = true; } }
				else if (*p == 'f') { if (word("false")) v.type = Json::Bool; }
				else if (*p == 'n') word("null");
				else
				{
					char num[64];
					size_t n = 0;
					while (p < end && n < sizeof num - 1 && strchr("+-0123456789.eE", *p) && *p) num[n++] = *p++;
					num[n] = 0;
					char* stop = nullptr;
					v.number = strtod(num, &stop);
					if (!n || *stop) ok = false;
					else v.type = Json::Number;
				}
				return v;
			}
		};
	}

	Json Json::parse(const std::string& text, bool* ok)
	{
		Parser ps{text.data(), text.data() + text.size()};
		Json v = ps.value(0);
		ps.space();
		if (ps.p != ps.end) ps.ok = false;
		if (ok) *ok = ps.ok;
		if (!ps.ok) return Json{};
		return v;	// (moved, not copied: an answer can be megabytes)
	}

	std::string Json::quote(const std::string& s)
	{
		std::string o = "\"";
		for (unsigned char c : s)
			if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
			else if (c < 0x20)
			{
				static const char* hex = "0123456789abcdef";
				o += "\\u00";
				o += hex[c >> 4];
				o += hex[c & 15];
			}
			else o += (char)c;
		return o + "\"";
	}

	const Json& Json::operator[](const char* key) const
	{
		static const Json none;
		for (auto& f : fields)
			if (f.first == key) return f.second;
		return none;
	}
}
