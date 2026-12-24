#include "http.h"
#include "version.h"
#include <cstdlib>
#include <curl/curl.h>
#include <unistd.h>

namespace app
{
	void httpInit() { curl_global_init(CURL_GLOBAL_DEFAULT); }

	const char* caBundle()
	{
		static const char* const path = []() -> const char* {
			for (const char* p : {"/etc/ssl/certs/ca-certificates.crt", "/etc/ssl/cert.pem"})
				if (access(p, R_OK) == 0) return p;
			return nullptr;
		}();
		return path;
	}

	std::string server(const char* real)
	{
#ifdef TWINANA_TEST_HOOKS
		if (const char* e = getenv("TWINANA_TEST_API")) return e;
#endif
		return real;
	}

	std::string urlEncode(const std::string& s)
	{
		static const char* hex = "0123456789ABCDEF";
		std::string o;
		for (unsigned char c : s)
			if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
			else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
		return o;
	}

	namespace
	{
		struct Sink { std::string* out; size_t max; const Http::Take* take; };
		size_t onData(char* p, size_t sz, size_t n, void* u)
		{
			Sink* s = (Sink*)u;
			if (s->take) return (*s->take)(p, sz * n) ? sz * n : 0;
			if (s->out->size() + sz * n > s->max) return 0;	// (an answer far larger than it should be: given up)
			s->out->append(p, sz * n);
			return sz * n;
		}
		int onProgress(void* u, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
		{
			const std::atomic<bool>* a = (const std::atomic<bool>*)u;
			return a && a->load() ? 1 : 0;
		}
	}

	Http::~Http() { if (h) curl_easy_cleanup(h); }

	HttpResult Http::perform(const std::string& url, const std::string* body, const std::vector<std::string>& headers, size_t maxBytes, const Take* take, long long from)
	{
		HttpResult r;
		if (!h) h = curl_easy_init();
		if (!h) { r.error = "curl"; return r; }
		curl_easy_reset(h);	// (the connection is kept)
		char err[CURL_ERROR_SIZE] = "";
		Sink sink{&r.body, maxBytes, take};
		static const std::string agent = std::string("Twinana/") + VERSION;
		curl_easy_setopt(h, CURLOPT_URL, url.c_str());
		curl_easy_setopt(h, CURLOPT_USERAGENT, agent.c_str());
		curl_easy_setopt(h, CURLOPT_PROTOCOLS_STR, "https");
#ifdef TWINANA_TEST_HOOKS
		if (getenv("TWINANA_TEST_API")) curl_easy_setopt(h, CURLOPT_PROTOCOLS_STR, "https,http");
#endif
		curl_easy_setopt(h, CURLOPT_REDIR_PROTOCOLS_STR, "https");
		curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
		curl_easy_setopt(h, CURLOPT_MAXREDIRS, 4L);
		curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
		if (!take) curl_easy_setopt(h, CURLOPT_ACCEPT_ENCODING, "");
		else
		{
			curl_easy_setopt(h, CURLOPT_FAILONERROR, 1L);
			curl_easy_setopt(h, CURLOPT_RESUME_FROM_LARGE, (curl_off_t)from);
		}
		curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 8L);
		curl_easy_setopt(h, CURLOPT_LOW_SPEED_LIMIT, 500L);	// (the handheld's Wi-Fi naps: a stalled transfer is dropped)
		curl_easy_setopt(h, CURLOPT_LOW_SPEED_TIME, 10L);
		curl_easy_setopt(h, CURLOPT_ERRORBUFFER, err);
		curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, onData);
		curl_easy_setopt(h, CURLOPT_WRITEDATA, &sink);
		curl_easy_setopt(h, CURLOPT_NOPROGRESS, 0L);
		curl_easy_setopt(h, CURLOPT_XFERINFOFUNCTION, onProgress);
		curl_easy_setopt(h, CURLOPT_XFERINFODATA, (void*)abort);
		if (caBundle()) curl_easy_setopt(h, CURLOPT_CAINFO, caBundle());
		curl_slist* list = nullptr;
		for (auto& s : headers) list = curl_slist_append(list, s.c_str());
		if (list) curl_easy_setopt(h, CURLOPT_HTTPHEADER, list);
		if (body)
		{
			curl_easy_setopt(h, CURLOPT_POSTFIELDS, body->c_str());
			curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE, (long)body->size());
		}
		CURLcode c = curl_easy_perform(h);
		if (c == CURLE_OK) curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &r.status);
		else r.error = err[0] ? err : curl_easy_strerror(c);
		curl_slist_free_all(list);
		curl_easy_setopt(h, CURLOPT_ERRORBUFFER, nullptr);	// (err is about to go)
		return r;
	}

	HttpResult Http::get(const std::string& url, size_t maxBytes) { return perform(url, nullptr, {}, maxBytes); }
	HttpResult Http::get(const std::string& url, const std::vector<std::string>& headers) { return perform(url, nullptr, headers, 16u << 20); }

	HttpResult Http::download(const std::string& url, long long from, const Take& take) { return perform(url, nullptr, {}, 0, &take, from); }

	HttpResult Http::post(const std::string& url, const std::string& body, const std::vector<std::string>& headers)
	{
		return perform(url, &body, headers, 16u << 20);
	}
}
