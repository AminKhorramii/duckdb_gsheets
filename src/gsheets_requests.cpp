#include "gsheets_requests.hpp"
#include "duckdb/common/exception.hpp"
#include "duckdb/common/http_util.hpp"
#include "duckdb/main/client_context.hpp"
#include "duckdb/main/database.hpp"
#include <chrono>

#ifndef EMSCRIPTEN
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <openssl/bio.h>
#include <thread>
#endif

namespace duckdb {


std::string perform_https_request(ClientContext &context, const std::string &host, const std::string &path,
                                  const std::string &token, HttpMethod method, const std::string &body,
                                  const std::string &content_type) {
	auto &db = DatabaseInstance::GetDatabase(context);

	// Build headers
	HTTPHeaders headers(db);
	headers.Insert("Authorization", StringUtil::Format("Bearer %s", token));

	if (!body.empty()) {
		headers.Insert("Content-Type", StringUtil::Format("%s", content_type));
		headers.Insert("Content-Length", StringUtil::Format("%s", std::to_string(body.length())));
	}

	// Build full URL
	std::string url = string("https://") + host + path;

	// Initialize HTTP parameters
	auto &http_util = HTTPUtil::Get(db);
	unique_ptr<HTTPParams> params = http_util.InitializeParameters(context, url);
	params->follow_location = false;
	params->keep_alive = false;

	// Handle GET requests with HTTPUtil
	if (method == HttpMethod::GET) {
		GetRequestInfo get_request(url, headers, *params, nullptr, nullptr);
		get_request.try_request = true;
		auto response = http_util.Request(get_request);
		return response->body;
	}

	// Handle POST/PUT requests
	// HTTPUtil's default implementation doesn't support POST/PUT yet,
	// so we use DuckDB's httplib directly (same library httpfs extension uses)
	if (method == HttpMethod::POST || method == HttpMethod::PUT) {
		// Try to use HTTPUtil first (in case it's been implemented)
		try {
			if (method == HttpMethod::POST) {
				PostRequestInfo post_request(url, headers, *params,
				                              (const_data_ptr_t)body.c_str(), body.length());
				post_request.try_request = true;
				auto response = http_util.Request(post_request);
				return response->body;
			} else {
				PutRequestInfo put_request(url, headers, *params,
				                            (const_data_ptr_t)body.c_str(), body.length(), content_type);
				put_request.try_request = true;
				auto response = http_util.Request(put_request);
				return response->body;
			}
		} catch (NotImplementedException &) {
			// HTTPUtil doesn't support POST/PUT yet, fall through to httplib
		}
	}

	throw IOException("Unsupported HTTP method");
}

std::string call_sheets_api(ClientContext &context, const std::string &spreadsheet_id, const std::string &token, const std::string &sheet_name,
                            const std::string &sheet_range, HttpMethod method, const std::string &body) {
	std::string host = "sheets.googleapis.com";
	Value value;
	if (context.TryGetCurrentSetting("gsheets_endpoint", value)) {
		host = value.ToString();
	}
	std::string path = "/v4/spreadsheets/" + spreadsheet_id + "/values/" + sheet_name;

	if (!sheet_range.empty()) {
		path += "!" + sheet_range;
	}

	if (method == HttpMethod::POST) {
		path += ":append";
		path += "?valueInputOption=USER_ENTERED";
	}

	return perform_https_request(context, host, path, token, method, body);
}

std::string delete_sheet_data(ClientContext &context, const std::string &spreadsheet_id, const std::string &token,
                              const std::string &sheet_name, const std::string &sheet_range) {
	std::string host = "sheets.googleapis.com";
	Value value;
	if (context.TryGetCurrentSetting("gsheets_endpoint", value)) {
		host = value.ToString();
	}
	std::string sheet_and_range = sheet_range.empty() ? sheet_name : sheet_name + "!" + sheet_range;
	std::string path = "/v4/spreadsheets/" + spreadsheet_id + "/values/" + sheet_and_range + ":clear";

	return perform_https_request(context, host, path, token, HttpMethod::POST, "{}");
}

std::string get_spreadsheet_metadata(ClientContext &context, const std::string &spreadsheet_id, const std::string &token) {
	std::string host = "sheets.googleapis.com";
	Value value;
	if (context.TryGetCurrentSetting("gsheets_endpoint", value)) {
		host = value.ToString();
	}
	std::string path = "/v4/spreadsheets/" + spreadsheet_id + "?&fields=sheets.properties";
	return perform_https_request(context, host, path, token, HttpMethod::GET, "");
}
} // namespace duckdb
