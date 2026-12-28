// console-covers.cpp - an extension of AutoBleem 2 that belongs to G-Drive Downloader: at each start of AutoBleem, before its
// menu shows a cover, it runs the App's console-covers.sh, which does the work. (C) Cobain Lee. License: GPL-3.0-or-later.
#include "gui/extension.h"

#include <string>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

class ConsoleCovers : public Extension {
public:
    explicit ConsoleCovers(ExtensionHost &host) : host_(host) { cover(); }

    // the Extensions list's Cross: the covers laid out again, and a word that it was done
    void run() override {
        const bool ok = cover();
        host_.notify("Console covers", ok ? "Your covers are shown" : "Some covers could not be shown", 0, 0);
        until_ = now() + 4;
    }
    void poll() override {
        if (until_ != 0 && now() >= until_) {
            until_ = 0;
            host_.clearNotification();
        }
    }

private:
    ExtensionHost &host_;
    long until_ = 0;

    static long now() {
        timespec t;
        clock_gettime(CLOCK_MONOTONIC, &t);
        return static_cast<long>(t.tv_sec);
    }
    bool cover() {
        const std::string app = host_.folder() + "/../../Apps/g-drive-downloader", script = app + "/console-covers.sh";
        // nothing chosen, or the App was removed
        if (access((app + "/console-covers").c_str(), F_OK) != 0 || access(script.c_str(), R_OK) != 0)
            return true;
        const pid_t pid = fork();
        if (pid == 0) {
            execl("/bin/sh", "sh", script.c_str(), static_cast<char *>(nullptr));
            _exit(127);
        }
        int st = -1;
        const bool ok = pid > 0 && waitpid(pid, &st, 0) == pid && WIFEXITED(st) && WEXITSTATUS(st) == 0;
        PLOG_INFO << script << (ok ? ": ok" : ": failed") << " (" << st << ")";
        return ok;
    }
};

AB_EXTENSION(ConsoleCovers)
