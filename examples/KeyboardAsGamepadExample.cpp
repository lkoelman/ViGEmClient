#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <crtdbg.h>
#include <corecrt.h>

#include <ViGEm/Client.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <exception>
#include <iostream>
#include <string>

namespace
{
    // Keep logging append-only and next to the executable so crashes still leave
    // behind a diagnostic artifact even when the shell disappears.
    class Logger
    {
    public:
        bool Initialize()
        {
            char modulePath[MAX_PATH] = {};
            const DWORD length = GetModuleFileNameA(nullptr, modulePath, MAX_PATH);
            if (length == 0 || length >= MAX_PATH)
            {
                return false;
            }

            std::string logPath(modulePath);
            const std::string::size_type separator = logPath.find_last_of("\\/");
            if (separator == std::string::npos)
            {
                logPath = "KeyboardAsGamepadExample.log";
            }
            else
            {
                logPath.resize(separator + 1);
                logPath += "KeyboardAsGamepadExample.log";
            }

            handle_ = CreateFileA(
                logPath.c_str(),
                FILE_APPEND_DATA,
                FILE_SHARE_READ | FILE_SHARE_WRITE,
                nullptr,
                OPEN_ALWAYS,
                FILE_ATTRIBUTE_NORMAL,
                nullptr);

            if (handle_ == INVALID_HANDLE_VALUE)
            {
                handle_ = nullptr;
                return false;
            }

            path_ = logPath;
            Log("logger initialized");
            return true;
        }

        ~Logger()
        {
            Close();
        }

        void Close()
        {
            if (handle_ != nullptr)
            {
                FlushFileBuffers(handle_);
                CloseHandle(handle_);
                handle_ = nullptr;
            }
        }

        const std::string& Path() const
        {
            return path_;
        }

        void Log(const std::string& message) const
        {
            if (handle_ == nullptr)
            {
                return;
            }

            SYSTEMTIME now = {};
            GetLocalTime(&now);

            char line[2048] = {};
            const int written = std::snprintf(
                line,
                sizeof(line),
                "[%04u-%02u-%02u %02u:%02u:%02u.%03u] %s\r\n",
                now.wYear,
                now.wMonth,
                now.wDay,
                now.wHour,
                now.wMinute,
                now.wSecond,
                now.wMilliseconds,
                message.c_str());

            if (written <= 0)
            {
                return;
            }

            DWORD bytesWritten = 0;
            const DWORD bytesToWrite = static_cast<DWORD>(written < static_cast<int>(sizeof(line)) ? written : sizeof(line) - 1);
            WriteFile(handle_, line, bytesToWrite, &bytesWritten, nullptr);
        }

        void LogAndFlush(const std::string& message) const
        {
            Log(message);
            Flush();
        }

        void Flush() const
        {
            if (handle_ != nullptr)
            {
                FlushFileBuffers(handle_);
            }
        }

    private:
        HANDLE handle_ = nullptr;
        std::string path_;
    };

    Logger g_logger;
    std::atomic_bool g_shouldExit{ false };

    std::string FormatWin32Error(const DWORD error)
    {
        char* messageBuffer = nullptr;
        const DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
        const DWORD length = FormatMessageA(
            flags,
            nullptr,
            error,
            MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            reinterpret_cast<LPSTR>(&messageBuffer),
            0,
            nullptr);

        std::string message = "Win32 error 0x" + std::to_string(static_cast<unsigned long long>(error));
        if (length != 0 && messageBuffer != nullptr)
        {
            message.assign(messageBuffer, length);
            while (!message.empty() && (message.back() == '\r' || message.back() == '\n' || message.back() == ' '))
            {
                message.pop_back();
            }
            LocalFree(messageBuffer);
        }

        char prefix[64] = {};
        std::snprintf(prefix, sizeof(prefix), "0x%08lX: ", static_cast<unsigned long>(error));
        return std::string(prefix) + message;
    }

    const char* VigemErrorToString(const VIGEM_ERROR error)
    {
        switch (error)
        {
        case VIGEM_ERROR_NONE:
            return "VIGEM_ERROR_NONE";
        case VIGEM_ERROR_BUS_NOT_FOUND:
            return "VIGEM_ERROR_BUS_NOT_FOUND";
        case VIGEM_ERROR_NO_FREE_SLOT:
            return "VIGEM_ERROR_NO_FREE_SLOT";
        case VIGEM_ERROR_INVALID_TARGET:
            return "VIGEM_ERROR_INVALID_TARGET";
        case VIGEM_ERROR_REMOVAL_FAILED:
            return "VIGEM_ERROR_REMOVAL_FAILED";
        case VIGEM_ERROR_ALREADY_CONNECTED:
            return "VIGEM_ERROR_ALREADY_CONNECTED";
        case VIGEM_ERROR_TARGET_UNINITIALIZED:
            return "VIGEM_ERROR_TARGET_UNINITIALIZED";
        case VIGEM_ERROR_TARGET_NOT_PLUGGED_IN:
            return "VIGEM_ERROR_TARGET_NOT_PLUGGED_IN";
        case VIGEM_ERROR_BUS_VERSION_MISMATCH:
            return "VIGEM_ERROR_BUS_VERSION_MISMATCH";
        case VIGEM_ERROR_BUS_ACCESS_FAILED:
            return "VIGEM_ERROR_BUS_ACCESS_FAILED";
        case VIGEM_ERROR_CALLBACK_ALREADY_REGISTERED:
            return "VIGEM_ERROR_CALLBACK_ALREADY_REGISTERED";
        case VIGEM_ERROR_CALLBACK_NOT_FOUND:
            return "VIGEM_ERROR_CALLBACK_NOT_FOUND";
        case VIGEM_ERROR_BUS_ALREADY_CONNECTED:
            return "VIGEM_ERROR_BUS_ALREADY_CONNECTED";
        case VIGEM_ERROR_BUS_INVALID_HANDLE:
            return "VIGEM_ERROR_BUS_INVALID_HANDLE";
        case VIGEM_ERROR_XUSB_USERINDEX_OUT_OF_RANGE:
            return "VIGEM_ERROR_XUSB_USERINDEX_OUT_OF_RANGE";
        case VIGEM_ERROR_INVALID_PARAMETER:
            return "VIGEM_ERROR_INVALID_PARAMETER";
        case VIGEM_ERROR_NOT_SUPPORTED:
            return "VIGEM_ERROR_NOT_SUPPORTED";
        case VIGEM_ERROR_WINAPI:
            return "VIGEM_ERROR_WINAPI";
        case VIGEM_ERROR_TIMED_OUT:
            return "VIGEM_ERROR_TIMED_OUT";
        case VIGEM_ERROR_IS_DISPOSING:
            return "VIGEM_ERROR_IS_DISPOSING";
        default:
            return "VIGEM_ERROR_UNKNOWN";
        }
    }

    std::string FormatVigemError(const VIGEM_ERROR error)
    {
        char buffer[128] = {};
        std::snprintf(
            buffer,
            sizeof(buffer),
            "%s (0x%08X)",
            VigemErrorToString(error),
            static_cast<unsigned int>(error));
        return buffer;
    }

    void LogVigemFailure(const char* operation, const VIGEM_ERROR error)
    {
        const std::string message = std::string(operation) + " failed with " + FormatVigemError(error);
        g_logger.LogAndFlush(message);
        std::cerr << message << std::endl;
    }

    void LogWin32Failure(const char* operation)
    {
        const std::string message = std::string(operation) + " failed with " + FormatWin32Error(GetLastError());
        g_logger.LogAndFlush(message);
        std::cerr << message << std::endl;
    }

    BOOL WINAPI ConsoleControlHandler(const DWORD controlType)
    {
        // Only handle explicit keyboard interrupts here. Window-close handling is
        // left to the terminal host to avoid participating in shared-console teardown.
        if (controlType == CTRL_C_EVENT || controlType == CTRL_BREAK_EVENT)
        {
            char message[96] = {};
            std::snprintf(message, sizeof(message), "console control event received: %lu", static_cast<unsigned long>(controlType));
            g_logger.LogAndFlush(message);
            g_shouldExit = true;
            return TRUE;
        }

        return FALSE;
    }

    LONG WINAPI UnhandledExceptionHandler(EXCEPTION_POINTERS* exceptionPointers)
    {
        DWORD code = 0;
        void* address = nullptr;

        // Record the raw SEH details before the process exits so postmortem
        // analysis has at least the exception code and faulting address.
        if (exceptionPointers != nullptr && exceptionPointers->ExceptionRecord != nullptr)
        {
            code = exceptionPointers->ExceptionRecord->ExceptionCode;
            address = exceptionPointers->ExceptionRecord->ExceptionAddress;
        }

        char message[256] = {};
        std::snprintf(
            message,
            sizeof(message),
            "unhandled SEH exception: code=0x%08lX address=%p",
            static_cast<unsigned long>(code),
            address);
        g_logger.LogAndFlush(message);
        return EXCEPTION_EXECUTE_HANDLER;
    }

    void InvalidParameterHandler(const wchar_t*,
        const wchar_t*,
        const wchar_t*,
        unsigned int,
        uintptr_t)
    {
        g_logger.LogAndFlush("CRT invalid parameter handler invoked");
        g_shouldExit = true;
    }

    void TerminateHandler()
    {
        try
        {
            // std::terminate usually means an exception escaped a boundary that
            // cannot propagate further, so log the active exception if there is one.
            const std::exception_ptr exception = std::current_exception();
            if (exception != nullptr)
            {
                try
                {
                    std::rethrow_exception(exception);
                }
                catch (const std::exception& ex)
                {
                    g_logger.LogAndFlush(std::string("std::terminate invoked after exception: ") + ex.what());
                }
                catch (...)
                {
                    g_logger.LogAndFlush("std::terminate invoked after unknown exception");
                }
            }
            else
            {
                g_logger.LogAndFlush("std::terminate invoked without active exception");
            }
        }
        catch (...)
        {
            g_logger.LogAndFlush("std::terminate handler failed while logging");
        }

        std::_Exit(3);
    }

    bool IsPressed(const int virtualKey)
    {
        return (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
    }

    SHORT AxisValue(const int negativeKey, const int positiveKey)
    {
        const bool negativePressed = IsPressed(negativeKey);
        const bool positivePressed = IsPressed(positiveKey);

        if (negativePressed == positivePressed)
        {
            return 0;
        }

        return negativePressed ? static_cast<SHORT>(-32767) : static_cast<SHORT>(32767);
    }

    XUSB_REPORT BuildReport()
    {
        XUSB_REPORT report;
        XUSB_REPORT_INIT(&report);

        report.sThumbLX = AxisValue('A', 'D');
        report.sThumbLY = AxisValue('S', 'W');
        report.sThumbRX = AxisValue(VK_LEFT, VK_RIGHT);
        report.sThumbRY = AxisValue(VK_DOWN, VK_UP);

        if (IsPressed(VK_NUMPAD4))
        {
            report.wButtons |= XUSB_GAMEPAD_X;
        }

        if (IsPressed(VK_NUMPAD8))
        {
            report.wButtons |= XUSB_GAMEPAD_Y;
        }

        if (IsPressed(VK_NUMPAD6))
        {
            report.wButtons |= XUSB_GAMEPAD_B;
        }

        if (IsPressed(VK_NUMPAD2))
        {
            report.wButtons |= XUSB_GAMEPAD_A;
        }

        return report;
    }

    void PrintMapping()
    {
        std::cout
            << "KeyboardAsGamepadExample\n"
            << "Virtual controller: Xbox 360\n"
            << "Mapping:\n"
            << "  W/A/S/D    -> Left stick up/left/down/right\n"
            << "  Arrow keys -> Right stick up/left/down/right\n"
            << "  Numpad 8   -> North (Y)\n"
            << "  Numpad 4   -> West (X)\n"
            << "  Numpad 6   -> East (B)\n"
            << "  Numpad 2   -> South (A)\n"
            << "Exit:\n"
            << "  Esc or Ctrl+C\n"
            << std::endl;
    }

    struct AppContext
    {
        PVIGEM_CLIENT client = nullptr;
        PVIGEM_TARGET target = nullptr;
        bool connected = false;
        bool targetAdded = false;
        bool cleanupComplete = false;

        void Cleanup()
        {
            // Make teardown idempotent so both normal exits and failure paths can
            // safely funnel through the same cleanup logic.
            if (cleanupComplete)
            {
                return;
            }

            cleanupComplete = true;
            g_logger.Log("cleanup start");

            if (targetAdded && client != nullptr && target != nullptr)
            {
                const auto removeError = vigem_target_remove(client, target);
                if (!VIGEM_SUCCESS(removeError))
                {
                    LogVigemFailure("Removing target", removeError);
                }
                else
                {
                    g_logger.Log("target removed");
                }

                targetAdded = false;
            }

            if (target != nullptr)
            {
                vigem_target_free(target);
                target = nullptr;
                g_logger.Log("target freed");
            }

            if (connected && client != nullptr)
            {
                vigem_disconnect(client);
                connected = false;
                g_logger.Log("client disconnected");
            }

            if (client != nullptr)
            {
                vigem_free(client);
                client = nullptr;
                g_logger.Log("client freed");
            }

            SetConsoleCtrlHandler(ConsoleControlHandler, FALSE);
            g_logger.LogAndFlush("cleanup complete");
        }

        ~AppContext()
        {
            Cleanup();
        }
    };

    void LogStartupMetadata()
    {
        char modulePath[MAX_PATH] = {};
        char currentDirectory[MAX_PATH] = {};

        if (GetModuleFileNameA(nullptr, modulePath, MAX_PATH) == 0)
        {
            std::strcpy(modulePath, "<unavailable>");
        }

        if (GetCurrentDirectoryA(MAX_PATH, currentDirectory) == 0)
        {
            std::strcpy(currentDirectory, "<unavailable>");
        }

        char message[1024] = {};
        std::snprintf(
            message,
            sizeof(message),
            "process start pid=%lu exe=%s cwd=%s",
            static_cast<unsigned long>(GetCurrentProcessId()),
            modulePath,
            currentDirectory);
        g_logger.Log(message);
    }

    int RunApplication()
    {
        if (!g_logger.Initialize())
        {
            std::cerr << "Failed to initialize log file next to executable." << std::endl;
            return 1;
        }

        std::cout << "Logging to: " << g_logger.Path() << std::endl;

        LogStartupMetadata();
        g_logger.Log("configuring process error handlers");

        // Disable modal crash/report UI so failures get logged and the process
        // returns control to the caller instead of hanging behind a dialog.
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
        _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
        _CrtSetReportMode(_CRT_ASSERT, 0);
        _CrtSetReportMode(_CRT_ERROR, 0);
        _set_invalid_parameter_handler(InvalidParameterHandler);
        std::set_terminate(TerminateHandler);
        SetUnhandledExceptionFilter(UnhandledExceptionHandler);

        if (!SetConsoleCtrlHandler(ConsoleControlHandler, TRUE))
        {
            LogWin32Failure("Installing console control handler");
            return 1;
        }

        g_logger.Log("console control handler installed");
        PrintMapping();
        g_logger.Log("mapping printed");

        AppContext app;
        app.client = vigem_alloc();
        if (app.client == nullptr)
        {
            g_logger.LogAndFlush("Failed to allocate ViGEm client");
            std::cerr << "Failed to allocate ViGEm client." << std::endl;
            return 1;
        }

        g_logger.Log("ViGEm client allocated");

        const auto connectError = vigem_connect(app.client);
        if (!VIGEM_SUCCESS(connectError))
        {
            LogVigemFailure("Connecting to ViGEm bus", connectError);
            return 1;
        }
        app.connected = true;
        g_logger.Log("ViGEm bus connected");

        app.target = vigem_target_x360_alloc();
        if (app.target == nullptr)
        {
            g_logger.LogAndFlush("Failed to allocate Xbox 360 target");
            std::cerr << "Failed to allocate Xbox 360 target." << std::endl;
            return 1;
        }

        g_logger.Log("Xbox 360 target allocated");

        const auto addError = vigem_target_add(app.client, app.target);
        if (!VIGEM_SUCCESS(addError))
        {
            LogVigemFailure("Adding Xbox 360 target", addError);
            return 1;
        }
        app.targetAdded = true;
        g_logger.Log("Xbox 360 target added");

        ULONG userIndex = 0;
        const auto userIndexError = vigem_target_x360_get_user_index(app.client, app.target, &userIndex);
        if (VIGEM_SUCCESS(userIndexError))
        {
            char message[128] = {};
            std::snprintf(message, sizeof(message), "virtual controller registered as XInput user index %lu", static_cast<unsigned long>(userIndex));
            std::cout << "Virtual controller registered as XInput user index " << userIndex << ".\n" << std::endl;
            g_logger.Log(message);
        }
        else
        {
            g_logger.Log(std::string("virtual controller registered, user index unavailable: ") + FormatVigemError(userIndexError));
            std::cout << "Virtual controller registered.\n" << std::endl;
        }

        XUSB_REPORT previousReport;
        XUSB_REPORT_INIT(&previousReport);

        const auto initialError = vigem_target_x360_update(app.client, app.target, previousReport);
        if (!VIGEM_SUCCESS(initialError))
        {
            LogVigemFailure("Sending initial report", initialError);
            return 1;
        }

        g_logger.Log("initial report sent");

        while (!g_shouldExit)
        {
            if (IsPressed(VK_ESCAPE))
            {
                g_logger.Log("escape pressed, requesting shutdown");
                g_shouldExit = true;
                break;
            }

            const XUSB_REPORT report = BuildReport();
            if (std::memcmp(&report, &previousReport, sizeof(XUSB_REPORT)) != 0)
            {
                // Only submit changed reports so the sample stays quiet and the
                // log remains focused on lifecycle and failure information.
                const auto updateError = vigem_target_x360_update(app.client, app.target, report);
                if (!VIGEM_SUCCESS(updateError))
                {
                    LogVigemFailure("Updating Xbox 360 report", updateError);
                    return 1;
                }

                previousReport = report;
            }

            Sleep(10);
        }

        g_logger.LogAndFlush("main loop exited normally");
        return 0;
    }
}

int main()
{
    try
    {
        const int exitCode = RunApplication();
        if (g_logger.Path().empty())
        {
            return exitCode;
        }

        char message[64] = {};
        std::snprintf(message, sizeof(message), "process exiting with code %d", exitCode);
        g_logger.LogAndFlush(message);
        return exitCode;
    }
    catch (const std::exception& ex)
    {
        g_logger.LogAndFlush(std::string("Unhandled C++ exception: ") + ex.what());
        std::cerr << "Unhandled exception: " << ex.what() << std::endl;
    }
    catch (...)
    {
        g_logger.LogAndFlush("Unhandled unknown C++ exception");
        std::cerr << "Unhandled unknown exception." << std::endl;
    }

    g_logger.LogAndFlush("process exiting with code 1 after exception");
    return 1;
}
