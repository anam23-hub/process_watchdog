// bridge.cpp - tiny web server that runs your UNCHANGED ./watchdog and shows its output in the browser.
#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <cstdio>
#include "httplib.h"
using namespace std;

vector<string> lines;      // every line the watchdog has printed so far
bool running = false;      // true while a watchdog run is in progress
mutex mtx;                 // protects lines + running (the reader thread and the web threads share them)

string escapeJson(string s) {
    string out = "";
    for (int i = 0; i < (int)s.length(); i++) {
        if (s[i] == '\\') out += "\\\\";
        else if (s[i] == '"') out += "\\\"";
        else if (s[i] == '\t') out += "\\t";
        else if ((unsigned char)s[i] >= 32) out += s[i];
    }
    return out;
}

// Runs the command and copies its output line by line into 'lines'
void runWatchdog(string cmd) {
    FILE* p = popen(cmd.c_str(), "r");
    char buf[512];
    while (p != NULL && fgets(buf, sizeof(buf), p)) {
        string s = buf;
        if (!s.empty() && s.back() == '\n') s.pop_back();
        lock_guard<mutex> g(mtx);
        lines.push_back(s);
    }
    if (p != NULL) pclose(p);
    lock_guard<mutex> g(mtx);
    running = false;
}

// Task names may only contain letters, digits and underscores (so nobody can inject shell commands)
bool safeName(string s) {
    if (s.empty()) return false;
    for (int i = 0; i < (int)s.length(); i++)
        if (!isalnum((unsigned char)s[i]) && s[i] != '_') return false;
    return true;
}

int main() {
    httplib::Server svr;

    // 1. Serve index.html
    svr.Get("/", [](const httplib::Request&, httplib::Response& res) {
        res.set_file_content("index.html", "text/html; charset=utf-8");
    });

    // 2. Start the watchdog:  /api/run?tasks=good,crash   (empty = run all tasks)
    svr.Get("/api/run", [&](const httplib::Request& req, httplib::Response& res) {
        string list = req.get_param_value("tasks");
        string cmd = "./watchdog";
        string name = "";
        list += ",";
        for (int i = 0; i < (int)list.length(); i++) {
            if (list[i] == ',') {
                if (safeName(name)) cmd += " " + name;
                name = "";
            } else name += list[i];
        }
        lock_guard<mutex> g(mtx);
        if (running) {
            res.set_content("{\"ok\":false,\"message\":\"A run is already in progress\"}", "application/json");
            return;
        }
        lines.clear();
        running = true;
        thread(runWatchdog, cmd + " 2>&1").detach();
        res.set_content("{\"ok\":true}", "application/json");
    });

    // 3. Poll for new output:  /api/status?since=12   (browser asks again until done is true)
    svr.Get("/api/status", [&](const httplib::Request& req, httplib::Response& res) {
        int since = req.has_param("since") ? atoi(req.get_param_value("since").c_str()) : 0;
        lock_guard<mutex> g(mtx);
        string json = "{\"lines\":[";
        for (int i = since; i < (int)lines.size(); i++) {
            if (i > since) json += ",";
            json += "\"" + escapeJson(lines[i]) + "\"";
        }
        json += string("],\"done\":") + (running ? "false" : "true") + "}";
        res.set_content(json, "application/json");
    });

    cout << "Running on http://localhost:8080\n";
    svr.listen("0.0.0.0", 8080);
    return 0;
}
