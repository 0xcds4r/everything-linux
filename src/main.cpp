#include "app/Application.h"

#include <csignal>
#include <cstdlib>
#include <dlfcn.h>
#include <execinfo.h>
#include <iostream>

namespace {

void crashHandler(int signal)
{
    std::cerr << "Signal " << signal << " received\n";
    void* frames[128];
    const int size = ::backtrace(frames, 128);
    for (int i = 0; i < size; ++i)
    {
        Dl_info info {};
        if (::dladdr(frames[i], &info) && info.dli_sname)
            std::cerr << "  #" << i << " " << info.dli_sname << "\n";
        else
            std::cerr << "  #" << i << " " << frames[i] << "\n";
    }
    std::exit(EXIT_FAILURE);
}

void installCrashHandler()
{
    std::signal(SIGSEGV, crashHandler);
    std::signal(SIGABRT, crashHandler);
    std::signal(SIGFPE, crashHandler);
    std::signal(SIGILL, crashHandler);
}

} // namespace

int main(int argc, char** argv)
{
    installCrashHandler();
    el::Application application;
    return application.run(argc, argv);
}
