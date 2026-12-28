// The extension "Console covers" loaded as AutoBleem loads it (its extension_runtime.cpp): the stamp, the start, the
// Extensions list's Cross, the frames after it.   ext <the .so> <the extension's folder on the stick>
#include "gui/extension.h"
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <memory>
#include <unistd.h>
struct Host : ExtensionHost {
    std::string where, id = "console-covers", said;
    int cleared = 0;
    AppBase &app() override { return *reinterpret_cast<AppBase *>(this); }
    const std::string &name() const override { return id; }
    const std::string &folder() const override { return where; }
    const std::string &stateDir() const override { return where; }
    bool networkUp() override { return false; }
    void requestRescan(ScanScope) override {}
    void reloadApps() override {}
    void reloadConfig() override {}
    void notify(const std::string &, const std::string &detail, uint64_t, uint64_t) override { said = detail; }
    void clearNotification() override { cleared++; }
    plog::IAppender *logAppender() override { return nullptr; }
    plog::Severity logSeverity() override { return plog::info; }
};
int main(int argc, char **argv) {
    void *so = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (argc < 3 || !so) { printf("not loaded: %s\n", dlerror()); return 1; }
    auto abi = reinterpret_cast<AbExtensionAbiFunction>(dlsym(so, "ab_extension_abi"));
    auto create = reinterpret_cast<AbExtensionCreateFunction>(dlsym(so, "ab_extension_create"));
    if (!abi || !create || strcmp(abi(), AB_SDK_STAMP) != 0) { printf("refused: %s, not %s\n", abi ? abi() : "", AB_SDK_STAMP); return 1; }
    Host host;
    host.where = argv[2];
    std::unique_ptr<Extension> e(create(host));
    printf("started");
    e->poll(); e->suspend(); e->resume(); e->run();
    printf(", said \"%s\"", host.said.c_str());
    for (int i = 0; i < 50 && !host.cleared; i++) { e->poll(); usleep(100000); }
    e->shutdown();
    printf(", cleared %d\n", host.cleared);
    return host.cleared == 1 ? 0 : 1;
}
