#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>

typedef void CURL;

namespace app
{
	struct HttpResult
	{
		long status = 0;	// 0: no answer (error says why)
		std::string body, error;
		bool ok() const { return status >= 200 && status < 300; }
	};

	// One connection's worth of HTTPS over BananaOS's own libcurl. Blocking, so only for a worker thread, one Http per
	// thread (a handle isn't shared) and kept, so the TLS connection is used again. Certificates are always checked.
	class Http
	{
	public:
		explicit Http(const std::atomic<bool>* abort = nullptr) : abort(abort) {}
		~Http();
		Http(const Http&) = delete;
		Http& operator=(const Http&) = delete;
		HttpResult get(const std::string& url, size_t maxBytes = 32u << 20);
		HttpResult get(const std::string& url, const std::vector<std::string>& headers);
		HttpResult post(const std::string& url, const std::string& body, const std::vector<std::string>& headers);
		typedef std::function<bool(const char*, size_t)> Take;	// false: no more of it
		// a large answer, from that byte on, piece by piece as it comes. An error's page isn't given
		HttpResult download(const std::string& url, long long from, const Take& take);
		bool stopped() const { return abort && *abort; }

	private:
		HttpResult perform(const std::string& url, const std::string* body, const std::vector<std::string>& headers, size_t maxBytes, const Take* take = nullptr, long long from = 0);
		CURL* h = nullptr;
		const std::atomic<bool>* abort;	// set: the transfer ends within a second
	};

	void httpInit();	// once, before any thread
	const char* caBundle();	// the system's certificates, nullptr: libcurl's own default
	std::string urlEncode(const std::string& s);
	// "https://id.twitch.tv" as it is. Only in a build for this computer's tests (never the handheld's), TWINANA_TEST_API
	// puts a stand-in server in its place
	std::string server(const char* real);
}
