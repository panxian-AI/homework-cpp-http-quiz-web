#include <algorithm>
#include <cctype>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include "src/questions.hpp"
#include "src/quiz.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

#ifdef _WIN32
using SocketHandle = SOCKET;
using SocketLength = int;
constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
using SocketHandle = int;
using SocketLength = socklen_t;
constexpr SocketHandle kInvalidSocket = -1;
#endif

namespace {

constexpr int kDefaultPort = 3000;
constexpr std::size_t kMaxHeaderBytes = 16 * 1024;
constexpr std::size_t kMaxBodyBytes = 64 * 1024;

struct HttpError : std::runtime_error {
    HttpError(int statusCode, const std::string& message)
        : std::runtime_error(message), status(statusCode) {}

    int status;
};

struct HttpRequest {
    std::string method;
    std::string target;
    std::string body;
};

struct HttpResponse {
    int status = 200;
    std::string contentType = "text/plain; charset=utf-8";
    std::string body;
};

const char* statusText(int status) {
    switch (status) {
        case 200:
            return "OK";
        case 400:
            return "Bad Request";
        case 404:
            return "Not Found";
        case 405:
            return "Method Not Allowed";
        case 413:
            return "Payload Too Large";
        case 500:
            return "Internal Server Error";
        default:
            return "Error";
    }
}

std::string trim(std::string value) {
    const std::size_t first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return "";
    }
    const std::size_t last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

std::string toLower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char character) {
        return static_cast<char>(std::tolower(character));
    });
    return value;
}

int hexValue(char character) {
    if (character >= '0' && character <= '9') {
        return character - '0';
    }
    if (character >= 'a' && character <= 'f') {
        return character - 'a' + 10;
    }
    if (character >= 'A' && character <= 'F') {
        return character - 'A' + 10;
    }
    return -1;
}

std::string urlDecode(std::string_view encoded, bool plusAsSpace) {
    std::string decoded;
    decoded.reserve(encoded.size());

    for (std::size_t index = 0; index < encoded.size(); ++index) {
        const char character = encoded[index];
        if (plusAsSpace && character == '+') {
            decoded.push_back(' ');
            continue;
        }

        if (character != '%') {
            decoded.push_back(character);
            continue;
        }

        if (index + 2 >= encoded.size()) {
            throw std::invalid_argument("URL 编码格式不正确。");
        }

        const int high = hexValue(encoded[index + 1]);
        const int low = hexValue(encoded[index + 2]);
        if (high < 0 || low < 0) {
            throw std::invalid_argument("URL 编码格式不正确。");
        }

        decoded.push_back(static_cast<char>((high << 4) | low));
        index += 2;
    }

    return decoded;
}

std::string jsonEscape(const std::string& value) {
    std::ostringstream escaped;
    static const char* hex = "0123456789abcdef";

    for (const unsigned char character : value) {
        switch (character) {
            case '"':
                escaped << "\\\"";
                break;
            case '\\':
                escaped << "\\\\";
                break;
            case '\b':
                escaped << "\\b";
                break;
            case '\f':
                escaped << "\\f";
                break;
            case '\n':
                escaped << "\\n";
                break;
            case '\r':
                escaped << "\\r";
                break;
            case '\t':
                escaped << "\\t";
                break;
            default:
                if (character < 0x20) {
                    escaped << "\\u00" << hex[(character >> 4) & 0x0f] << hex[character & 0x0f];
                } else {
                    escaped << static_cast<char>(character);
                }
                break;
        }
    }

    return escaped.str();
}

void closeSocket(SocketHandle socket) {
#ifdef _WIN32
    ::closesocket(socket);
#else
    ::close(socket);
#endif
}

bool sendAll(SocketHandle socket, const std::string& data) {
    std::size_t sent = 0;

    while (sent < data.size()) {
#ifdef _WIN32
        const int written = ::send(
            socket,
            data.data() + sent,
            static_cast<int>(data.size() - sent),
            0);
#else
        const ssize_t written = ::send(socket, data.data() + sent, data.size() - sent, 0);
#endif
        if (written <= 0) {
            return false;
        }
        sent += static_cast<std::size_t>(written);
    }

    return true;
}

void setSocketTimeout(SocketHandle socket) {
#ifdef _WIN32
    DWORD timeoutMs = 10000;
    ::setsockopt(
        socket,
        SOL_SOCKET,
        SO_RCVTIMEO,
        reinterpret_cast<const char*>(&timeoutMs),
        sizeof(timeoutMs));
    ::setsockopt(
        socket,
        SOL_SOCKET,
        SO_SNDTIMEO,
        reinterpret_cast<const char*>(&timeoutMs),
        sizeof(timeoutMs));
#else
    timeval timeout{};
    timeout.tv_sec = 10;
    timeout.tv_usec = 0;
    ::setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    ::setsockopt(socket, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
#endif
}

HttpResponse textError(int status, const std::string& message) {
    return HttpResponse{
        status,
        "text/plain; charset=utf-8",
        message + "\n",
    };
}

HttpResponse jsonError(int status, const std::string& message) {
    return HttpResponse{
        status,
        "application/json; charset=utf-8",
        "{\"error\":\"" + jsonEscape(message) + "\"}",
    };
}

bool isApiTarget(const std::string& target) {
    return target.rfind("/api/", 0) == 0;
}

HttpResponse errorForTarget(int status, const std::string& message, const std::string& target) {
    return isApiTarget(target) ? jsonError(status, message) : textError(status, message);
}

HttpRequest readHttpRequest(SocketHandle client) {
    std::string raw;
    raw.reserve(4096);
    char buffer[4096];

    std::size_t headerEnd = std::string::npos;
    while (headerEnd == std::string::npos) {
        if (raw.size() > kMaxHeaderBytes) {
            throw HttpError(413, "请求头过大。");
        }

#ifdef _WIN32
        const int received = ::recv(client, buffer, static_cast<int>(sizeof(buffer)), 0);
#else
        const ssize_t received = ::recv(client, buffer, sizeof(buffer), 0);
#endif
        if (received <= 0) {
            throw HttpError(400, "请求读取失败。");
        }

        raw.append(buffer, static_cast<std::size_t>(received));
        headerEnd = raw.find("\r\n\r\n");
    }

    if (headerEnd > kMaxHeaderBytes) {
        throw HttpError(413, "请求头过大。");
    }

    const std::string headerBlock = raw.substr(0, headerEnd);
    std::istringstream headerStream(headerBlock);
    std::string requestLine;
    if (!std::getline(headerStream, requestLine)) {
        throw HttpError(400, "请求格式不正确。");
    }

    if (!requestLine.empty() && requestLine.back() == '\r') {
        requestLine.pop_back();
    }

    HttpRequest request;
    std::istringstream requestLineStream(requestLine);
    std::string version;
    if (!(requestLineStream >> request.method >> request.target >> version)) {
        throw HttpError(400, "请求格式不正确。");
    }

    if (request.method.empty() || request.target.empty()) {
        throw HttpError(400, "请求格式不正确。");
    }

    std::size_t contentLength = 0;
    std::string line;
    while (std::getline(headerStream, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        const std::size_t colon = line.find(':');
        if (colon == std::string::npos) {
            continue;
        }

        const std::string key = toLower(trim(line.substr(0, colon)));
        const std::string value = trim(line.substr(colon + 1));

        if (key == "content-length") {
            if (value.empty() ||
                !std::all_of(value.begin(), value.end(), [](unsigned char character) {
                    return std::isdigit(character) != 0;
                })) {
                throw HttpError(400, "Content-Length 不合法。");
            }

            try {
                contentLength = std::stoull(value);
            } catch (const std::exception&) {
                throw HttpError(400, "Content-Length 不合法。");
            }
        }
    }

    if (contentLength > kMaxBodyBytes) {
        throw HttpError(413, "请求内容过大。");
    }

    request.body = raw.substr(headerEnd + 4);
    while (request.body.size() < contentLength) {
#ifdef _WIN32
        const int received = ::recv(client, buffer, static_cast<int>(sizeof(buffer)), 0);
#else
        const ssize_t received = ::recv(client, buffer, sizeof(buffer), 0);
#endif
        if (received <= 0) {
            throw HttpError(400, "请求体读取失败。");
        }
        request.body.append(buffer, static_cast<std::size_t>(received));
    }

    if (request.body.size() > contentLength) {
        request.body.resize(contentLength);
    }

    return request;
}

std::string readTextFile(const fs::path& filePath, bool& ok) {
    std::ifstream input(filePath, std::ios::binary);
    if (!input) {
        ok = false;
        return "";
    }

    std::ostringstream contents;
    contents << input.rdbuf();
    ok = input.good() || input.eof();
    return contents.str();
}

std::string mimeTypeFor(const fs::path& filePath) {
    const std::string extension = toLower(filePath.extension().string());
    if (extension == ".html") {
        return "text/html; charset=utf-8";
    }
    if (extension == ".css") {
        return "text/css; charset=utf-8";
    }
    if (extension == ".js") {
        return "text/javascript; charset=utf-8";
    }
    if (extension == ".json") {
        return "application/json; charset=utf-8";
    }
    if (extension == ".svg") {
        return "image/svg+xml";
    }
    if (extension == ".png") {
        return "image/png";
    }
    if (extension == ".jpg" || extension == ".jpeg") {
        return "image/jpeg";
    }
    if (extension == ".ico") {
        return "image/x-icon";
    }
    return "application/octet-stream";
}

HttpResponse serveStatic(const std::string& requestPath) {
    std::string path = requestPath;
    if (path == "/" || path == "/index.html") {
        path = "/index.html";
    } else if (path == "/quiz" || path == "/quiz/") {
        path = "/quiz.html";
    }

    if (path.empty() || path.front() != '/') {
        return textError(404, "页面没有找到。");
    }

    const std::string relativeText = path.substr(1);
    if (relativeText.empty()) {
        return textError(404, "页面没有找到。");
    }

    if (relativeText.find('\0') != std::string::npos ||
        relativeText.find('\\') != std::string::npos) {
        return textError(404, "页面没有找到。");
    }

    fs::path relativePath(relativeText);
    if (relativePath.is_absolute() || relativePath.has_root_name()) {
        return textError(404, "页面没有找到。");
    }

    relativePath = relativePath.lexically_normal();
    for (const fs::path& part : relativePath) {
        if (part == "..") {
            return textError(404, "页面没有找到。");
        }
    }

    std::error_code error;
    const fs::path publicRoot = fs::weakly_canonical(fs::current_path() / "public", error);
    if (error) {
        return textError(500, "静态资源目录不可用。");
    }

    const fs::path filePath = fs::weakly_canonical(publicRoot / relativePath, error);
    if (error) {
        return textError(404, "页面没有找到。");
    }

    const std::string rootText = publicRoot.string();
    const std::string fileText = filePath.string();
    const bool insidePublic =
        fileText == rootText ||
        (fileText.size() > rootText.size() &&
         fileText.compare(0, rootText.size(), rootText) == 0 &&
         fileText[rootText.size()] == fs::path::preferred_separator);

    if (!insidePublic || !fs::is_regular_file(filePath, error) || error) {
        return textError(404, "页面没有找到。");
    }

    bool readOk = false;
    std::string body = readTextFile(filePath, readOk);
    if (!readOk) {
        return textError(500, "静态资源读取失败。");
    }

    return HttpResponse{
        200,
        mimeTypeFor(filePath),
        std::move(body),
    };
}

std::string buildQuizJson() {
    const std::vector<ServedQuestion> quiz = drawQuestions();
    std::ostringstream json;
    json << "{\"count\":" << quiz.size()
         << ",\"bankSize\":" << allQuestions().size()
         << ",\"questions\":[";

    for (std::size_t index = 0; index < quiz.size(); ++index) {
        const ServedQuestion& question = quiz[index];
        if (index != 0) {
            json << ',';
        }

        json << "{\"id\":\"" << jsonEscape(question.id)
             << "\",\"title\":\"" << jsonEscape(question.title)
             << "\",\"category\":\"" << jsonEscape(question.category)
             << "\",\"topic\":\"" << jsonEscape(question.topic)
             << "\",\"difficulty\":\"" << jsonEscape(question.difficulty)
             << "\",\"prompt\":\"" << jsonEscape(question.prompt)
             << "\",\"code\":\"" << jsonEscape(question.code)
             << "\",\"options\":[";

        for (std::size_t optionIndex = 0; optionIndex < question.options.size(); ++optionIndex) {
            if (optionIndex != 0) {
                json << ',';
            }
            json << '"' << jsonEscape(question.options[optionIndex]) << '"';
        }

        json << "]}";
    }

    json << "]}";
    return json.str();
}

std::string buildAiQuestionsJson() {
    const std::vector<Question> bank = allQuestions();
    std::unordered_set<std::string> builtInIds;
    for (const Question& q : questionBank()) {
        builtInIds.insert(q.id);
    }
    std::ostringstream json;
    json << "{\"bankSize\":" << bank.size() << ",\"builtIn\":" << questionBank().size()
         << ",\"aiCount\":" << (bank.size() - builtInIds.size()) << ",\"questions\":[";
    bool first = true;
    for (const Question& q : bank) {
        if (builtInIds.count(q.id) != 0) {
            continue;
        }
        if (!first) {
            json << ',';
        }
        first = false;
        json << "{\"id\":\"" << jsonEscape(q.id)
             << "\",\"title\":\"" << jsonEscape(q.title)
             << "\",\"category\":\"" << jsonEscape(q.category)
             << "\",\"topic\":\"" << jsonEscape(q.topic)
             << "\",\"difficulty\":\"" << jsonEscape(q.difficulty)
             << "\",\"prompt\":\"" << jsonEscape(q.prompt)
             << "\",\"code\":\"" << jsonEscape(q.code)
             << "\",\"options\":[";
        for (std::size_t j = 0; j < q.options.size(); ++j) {
            if (j != 0) {
                json << ',';
            }
            json << '"' << jsonEscape(q.options[j]) << '"';
        }
        json << "],\"correctIndex\":" << q.correctIndex
             << ",\"explanation\":\"" << jsonEscape(q.explanation) << "\"}";
    }
    json << "]}";
    return json.str();
}

std::vector<SubmittedAnswer> parseAnswerForm(const std::string& body) {
    std::vector<std::string> ids;
    std::vector<std::string> selections;

    std::size_t cursor = 0;
    while (cursor < body.size()) {
        const std::size_t next = body.find('&', cursor);
        const std::size_t end = next == std::string::npos ? body.size() : next;
        const std::string pair = body.substr(cursor, end - cursor);

        if (!pair.empty()) {
            const std::size_t equals = pair.find('=');
            const std::string rawKey = equals == std::string::npos ? pair : pair.substr(0, equals);
            const std::string rawValue = equals == std::string::npos ? "" : pair.substr(equals + 1);
            const std::string key = urlDecode(rawKey, true);
            const std::string value = urlDecode(rawValue, true);

            if (key == "id") {
                ids.push_back(value);
            } else if (key == "selected") {
                selections.push_back(value);
            }
        }

        if (next == std::string::npos) {
            break;
        }
        cursor = next + 1;
    }

    if (ids.size() != kQuizSize || selections.size() != kQuizSize) {
        throw std::invalid_argument("请提交 5 道题的答案。");
    }

    std::vector<SubmittedAnswer> answers;
    answers.reserve(kQuizSize);
    for (std::size_t index = 0; index < kQuizSize; ++index) {
        answers.push_back(SubmittedAnswer{ids[index], selections[index]});
    }

    return answers;
}

std::string buildReportJson(const GradeReport& report) {
    std::ostringstream json;
    json << "{\"score\":" << report.score
         << ",\"total\":" << kQuizSize
         << ",\"results\":[";

    for (std::size_t index = 0; index < report.results.size(); ++index) {
        const GradedQuestion& result = report.results[index];
        if (index != 0) {
            json << ',';
        }

        json << "{\"id\":\"" << jsonEscape(result.id)
             << "\",\"selected\":\"" << jsonEscape(result.selected)
             << "\",\"correct\":" << (result.correct ? "true" : "false")
             << ",\"correctAnswer\":\"" << jsonEscape(result.correctAnswer)
             << "\",\"explanation\":\"" << jsonEscape(result.explanation)
             << "\"}";
    }

    json << "]}";
    return json.str();
}

HttpResponse handleRequest(const HttpRequest& request) {
    const std::size_t queryStart = request.target.find('?');
    const std::string encodedPath =
        request.target.substr(0, queryStart == std::string::npos ? request.target.size() : queryStart);
    const std::string path = urlDecode(encodedPath, false);

    if (path == "/api/quiz") {
        if (request.method != "GET") {
            return jsonError(405, "请求方法不被允许。");
        }
        return HttpResponse{200, "application/json; charset=utf-8", buildQuizJson()};
    }

    if (path == "/api/questions") {
        if (request.method == "GET") {
            return HttpResponse{200, "application/json; charset=utf-8", buildAiQuestionsJson()};
        }
        if (request.method == "POST") {
            Question question;
            if (!parseQuestionJson(request.body, question)) {
                return jsonError(400, "题目 JSON 格式不正确。");
            }
            if (!addAiQuestion(question)) {
                return jsonError(400, "题目未通过校验，或 id 与已有题目重复。");
            }
            return HttpResponse{
                200,
                "application/json; charset=utf-8",
                "{\"ok\":true,\"bankSize\":" +
                    std::to_string(allQuestions().size()) + "}",
            };
        }
        if (request.method == "DELETE") {
            const std::size_t queryStart = request.target.find('?');
            std::string id;
            if (queryStart != std::string::npos) {
                const std::string query = request.target.substr(queryStart + 1);
                const std::size_t eq = query.find('=');
                if (query.rfind("id=", 0) == 0 && eq != std::string::npos) {
                    id = urlDecode(query.substr(eq + 1), true);
                }
            }
            if (id.empty()) {
                return jsonError(400, "缺少题目 id。");
            }
            if (!removeAiQuestion(id)) {
                return jsonError(404, "没有找到该题，或该题不是 AI 入库题。");
            }
            return HttpResponse{200, "application/json; charset=utf-8", "{\"ok\":true}"};
        }
        return jsonError(405, "请求方法不被允许。");
    }

    if (path == "/api/submit") {
        if (request.method != "POST") {
            return jsonError(405, "请求方法不被允许。");
        }

        const std::vector<SubmittedAnswer> answers = parseAnswerForm(request.body);
        const GradeReport report = gradeAnswers(answers);
        return HttpResponse{200, "application/json; charset=utf-8", buildReportJson(report)};
    }

    if (isApiTarget(path)) {
        return jsonError(404, "接口不存在。");
    }

    if (request.method != "GET" && request.method != "HEAD") {
        return textError(405, "请求方法不被允许。");
    }

    return serveStatic(path);
}

void sendResponse(SocketHandle client, const HttpResponse& response, bool headOnly) {
    std::ostringstream header;
    header << "HTTP/1.1 " << response.status << ' ' << statusText(response.status) << "\r\n"
           << "Content-Type: " << response.contentType << "\r\n"
           << "Content-Length: " << response.body.size() << "\r\n"
           << "Connection: close\r\n"
           << "Cache-Control: no-store\r\n"
           << "X-Content-Type-Options: nosniff\r\n"
           << "X-Frame-Options: DENY\r\n"
           << "\r\n";

    std::string data = header.str();
    if (!headOnly) {
        data += response.body;
    }

    sendAll(client, data);
}

void handleClient(SocketHandle client) {
    HttpRequest request;
    HttpResponse response;

    try {
        request = readHttpRequest(client);
        response = handleRequest(request);
    } catch (const HttpError& error) {
        response = errorForTarget(error.status, error.what(), request.target);
    } catch (const std::invalid_argument& error) {
        response = errorForTarget(400, error.what(), request.target);
    } catch (const std::exception& error) {
        response = errorForTarget(500, "服务暂时开小差了。", request.target);
        std::cerr << "[server] " << error.what() << '\n';
    }

    if (!request.method.empty()) {
        std::cout << request.method << ' ' << request.target << " -> " << response.status << '\n';
    }

    sendResponse(client, response, request.method == "HEAD");
}

int parsePort(int argc, char* argv[]) {
    std::string text;
    if (argc > 1) {
        text = argv[1];
    } else if (const char* environmentPort = std::getenv("PORT")) {
        text = environmentPort;
    }

    if (text.empty()) {
        return kDefaultPort;
    }

    std::size_t parsedCharacters = 0;
    int port = 0;
    try {
        port = std::stoi(text, &parsedCharacters);
    } catch (const std::exception&) {
        return -1;
    }

    if (parsedCharacters != text.size() || port < 1 || port > 65535) {
        return -1;
    }
    return port;
}

bool initializeNetwork() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        std::cerr << "Winsock 初始化失败。\n";
        return false;
    }
#else
    std::signal(SIGPIPE, SIG_IGN);
#endif
    return true;
}

void shutdownNetwork() {
#ifdef _WIN32
    WSACleanup();
#endif
}

}  // namespace

int main(int argc, char* argv[]) {
    const int port = parsePort(argc, argv);
    if (port < 0) {
        std::cerr << "端口不合法。用法：algo_quiz_server.exe [1-65535]\n";
        return 1;
    }

    if (!initializeNetwork()) {
        return 1;
    }

    SocketHandle serverSocket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSocket == kInvalidSocket) {
        std::cerr << "创建监听套接字失败。\n";
        shutdownNetwork();
        return 1;
    }

    int reuse = 1;
#ifdef _WIN32
    ::setsockopt(
        serverSocket,
        SOL_SOCKET,
        SO_REUSEADDR,
        reinterpret_cast<const char*>(&reuse),
        sizeof(reuse));
#else
    ::setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(static_cast<unsigned short>(port));

#ifdef _WIN32
    const int bindResult =
        ::bind(serverSocket, reinterpret_cast<sockaddr*>(&address), sizeof(address));
    if (bindResult == SOCKET_ERROR) {
#else
    if (::bind(serverSocket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
#endif
        std::cerr << "端口 " << port << " 绑定失败，请换一个端口。\n";
        closeSocket(serverSocket);
        shutdownNetwork();
        return 1;
    }

    if (::listen(serverSocket, SOMAXCONN) != 0) {
        std::cerr << "开始监听失败。\n";
        closeSocket(serverSocket);
        shutdownNetwork();
        return 1;
    }

    std::cout << "\n  C++ 算法答题服务已启动\n"
              << "  http://127.0.0.1:" << port << "\n"
              << "  按 Ctrl+C 停止服务\n\n"
              << std::flush;

    while (true) {
        sockaddr_in clientAddress{};
        SocketLength clientLength = sizeof(clientAddress);
        SocketHandle client =
            ::accept(serverSocket, reinterpret_cast<sockaddr*>(&clientAddress), &clientLength);

        if (client == kInvalidSocket) {
            std::cerr << "接受连接失败，继续监听。\n";
            continue;
        }

        setSocketTimeout(client);
        handleClient(client);
        closeSocket(client);
    }

    closeSocket(serverSocket);
    shutdownNetwork();
    return 0;
}
