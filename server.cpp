// Receives a CSV path over HTTP and sends back the location of the backup.
// If the request is invalid or the source file is missing, it sends an error
// and waits for the next request.
#include "backup.h"
#include "third_party/httplib.h"
#include "third_party/json.hpp"

#include <iostream>
#include <string>

using json = nlohmann::json;
namespace fs = std::filesystem;

bool has_source_path(const json& input)
{
    return input.is_object() && input.contains("source_path") &&
           input.at("source_path").is_string();
}

void send_error(httplib::Response& response, int status, const std::string& message)
{
    json result = {{"success", false}, {"error", message}};

    response.status = status;
    response.set_content(result.dump(), "application/json");
}

void handle_backup(const httplib::Request& request, httplib::Response& response)
{
    json input = json::parse(request.body, nullptr, false);

    if (!has_source_path(input))
    {
        send_error(response, 400, "Request body must be JSON with a string source_path");
        return;
    }

    fs::path source_path = input.at("source_path").get<std::string>();

    if (!fs::exists(source_path))
    {
        send_error(response, 404, "Source file not found: " + source_path.string());
        return;
    }

    if (!fs::is_regular_file(source_path))
    {
        send_error(response, 400, "Source is not a file: " + source_path.string());
        return;
    }

    try
    {
        fs::path backup_path = create_backup(source_path);
        json result = {{"success", true}, {"backup_path", backup_path.string()}};

        response.status = 201;
        response.set_content(result.dump(), "application/json");
    }
    catch (const fs::filesystem_error& error)
    {
        send_error(response, 500, std::string("Could not create backup: ") + error.what());
    }
}

int main()
{
    httplib::Server server;
    server.Post("/backup", handle_backup);

    std::cout << "Starting CSV backup service on port 8362\n";

    if (!server.listen("127.0.0.1", 8362))
    {
        std::cerr << "Could not start the server.\n";
        return 1;
    }

    return 0;
}
