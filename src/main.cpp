#include "common.h"
#include "ftp_client.h"
#include "sftp_client.h"
#include "bookmarks.h"
#include "command_parser.h"
#include <iostream>
#include <cstring>

using namespace ctyftp;

void print_usage(const char* program_name) {
    std::cout << "CtyFTP - A modern FTP/FTPS/SFTP client\n\n";
    std::cout << "Usage:\n";
    std::cout << "  " << program_name << " ftp [options]\n";
    std::cout << "  " << program_name << " sftp [options]\n";
    std::cout << "  " << program_name << " connect <name>\n";
    std::cout << "  " << program_name << " list-connections\n";
    std::cout << "  " << program_name << " remove-connection <name>\n\n";

    std::cout << "FTP Options:\n";
    std::cout << "  -h, --host <host>       Server hostname or IP\n";
    std::cout << "  -p, --port <port>       Port number (default: 21)\n";
    std::cout << "  -u, --user <user>       Username\n";
    std::cout << "  -s, --secure            Use FTPS (secure FTP)\n";
    std::cout << "  -v, --verbose           Enable verbose output\n\n";

    std::cout << "SFTP Options:\n";
    std::cout << "  -h, --host <host>       Server hostname or IP\n";
    std::cout << "  -p, --port <port>       Port number (default: 22)\n";
    std::cout << "  -u, --user <user>       Username\n";
    std::cout << "  -v, --verbose           Enable verbose output\n\n";

    std::cout << "Examples:\n";
    std::cout << "  " << program_name << " ftp -h ftp.example.com -u myuser\n";
    std::cout << "  " << program_name << " ftp -h ftp.example.com -u myuser -s\n";
    std::cout << "  " << program_name << " sftp -h sftp.example.com -u myuser\n";
    std::cout << "  " << program_name << " connect myserver\n";
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    std::string command = argv[1];

    // List connections
    if (command == "list-connections") {
        BookmarkManager bookmarks;

        auto names = bookmarks.list_names();
        if (names.empty()) {
            std::cout << colors::YELLOW << "No saved connections found." << colors::RESET << std::endl;
            std::cout << "\nSave a connection using the 'save-connection' command in the REPL:\n";
            std::cout << "  ftp> save-connection myserver\n";
            return 0;
        }

        std::cout << colors::BOLD << "Saved connections:" << colors::RESET << "\n\n";

        for (const auto& name : names) {
            auto conn = bookmarks.get_connection(name);
            if (conn) {
                std::cout << "  " << colors::CYAN << colors::BOLD << name << colors::RESET << " - ";
                std::cout << colors::DIM << protocol_to_string(conn->protocol) << "://"
                          << conn->user << "@" << conn->host << ":" << conn->port << colors::RESET;

                if (!conn->description.empty()) {
                    std::cout << " (" << conn->description << ")";
                }
                std::cout << "\n";
            }
        }

        std::cout << "\nConnect using: " << colors::GREEN << argv[0] << " connect <name>"
                  << colors::RESET << std::endl;
        return 0;
    }

    // Remove connection
    if (command == "remove-connection") {
        if (argc < 3) {
            std::cerr << colors::RED << "Usage: " << argv[0] << " remove-connection <name>"
                      << colors::RESET << std::endl;
            return 1;
        }

        std::string name = argv[2];
        BookmarkManager bookmarks;

        if (bookmarks.remove_connection(name)) {
            std::cout << colors::GREEN << "Connection '" << name << "' removed successfully"
                      << colors::RESET << std::endl;
            return 0;
        } else {
            std::cerr << colors::RED << "Connection '" << name << "' not found"
                      << colors::RESET << std::endl;
            return 1;
        }
    }

    // Connect using saved connection
    if (command == "connect") {
        if (argc < 3) {
            std::cerr << colors::RED << "Usage: " << argv[0] << " connect <name>"
                      << colors::RESET << std::endl;
            return 1;
        }

        std::string name = argv[2];
        BookmarkManager bookmarks;

        auto conn = bookmarks.get_connection(name);
        if (!conn) {
            std::cerr << colors::RED << "Connection '" << name << "' not found"
                      << colors::RESET << std::endl;
            std::cerr << "Use '" << argv[0] << " list-connections' to see available connections\n";
            return 1;
        }

        std::cout << "Connecting to " << colors::CYAN << name << colors::RESET
                  << " (" << protocol_to_string(conn->protocol) << "://"
                  << conn->host << ":" << conn->port << ")...\n";

        std::string password = get_password("Password for " + conn->user + ": ");

        bool verbose = false;
        for (int i = 3; i < argc; ++i) {
            if (std::strcmp(argv[i], "-v") == 0 || std::strcmp(argv[i], "--verbose") == 0) {
                verbose = true;
            }
        }

        switch (conn->protocol) {
            case Protocol::FTP:
                run_ftp_client(conn->host, conn->port, conn->user, password, false, verbose);
                break;
            case Protocol::FTPS:
                run_ftp_client(conn->host, conn->port, conn->user, password, true, verbose);
                break;
            case Protocol::SFTP:
#ifdef HAVE_LIBSSH
                run_sftp_client(conn->host, conn->port, conn->user, password, verbose);
#else
                std::cerr << colors::RED << "SFTP support not compiled in"
                          << colors::RESET << std::endl;
                return 1;
#endif
                break;
        }

        return 0;
    }

    // FTP connection
    if (command == "ftp") {
        std::string host;
        uint16_t port = 21;
        std::string user;
        bool secure = false;
        bool verbose = false;

        // Parse arguments
        for (int i = 2; i < argc; ++i) {
            if ((std::strcmp(argv[i], "-h") == 0 || std::strcmp(argv[i], "--host") == 0) && i + 1 < argc) {
                host = argv[++i];
            } else if ((std::strcmp(argv[i], "-p") == 0 || std::strcmp(argv[i], "--port") == 0) && i + 1 < argc) {
                port = std::atoi(argv[++i]);
            } else if ((std::strcmp(argv[i], "-u") == 0 || std::strcmp(argv[i], "--user") == 0) && i + 1 < argc) {
                user = argv[++i];
            } else if (std::strcmp(argv[i], "-s") == 0 || std::strcmp(argv[i], "--secure") == 0) {
                secure = true;
            } else if (std::strcmp(argv[i], "-v") == 0 || std::strcmp(argv[i], "--verbose") == 0) {
                verbose = true;
            }
        }

        if (host.empty() || user.empty()) {
            std::cerr << colors::RED << "Missing required arguments: --host and --user"
                      << colors::RESET << std::endl;
            print_usage(argv[0]);
            return 1;
        }

        std::string password = get_password("Password: ");
        run_ftp_client(host, port, user, password, secure, verbose);
        return 0;
    }

    // SFTP connection
    if (command == "sftp") {
#ifndef HAVE_LIBSSH
        std::cerr << colors::RED << "SFTP support not compiled in"
                  << colors::RESET << std::endl;
        return 1;
#else
        std::string host;
        uint16_t port = 22;
        std::string user;
        bool verbose = false;

        // Parse arguments
        for (int i = 2; i < argc; ++i) {
            if ((std::strcmp(argv[i], "-h") == 0 || std::strcmp(argv[i], "--host") == 0) && i + 1 < argc) {
                host = argv[++i];
            } else if ((std::strcmp(argv[i], "-p") == 0 || std::strcmp(argv[i], "--port") == 0) && i + 1 < argc) {
                port = std::atoi(argv[++i]);
            } else if ((std::strcmp(argv[i], "-u") == 0 || std::strcmp(argv[i], "--user") == 0) && i + 1 < argc) {
                user = argv[++i];
            } else if (std::strcmp(argv[i], "-v") == 0 || std::strcmp(argv[i], "--verbose") == 0) {
                verbose = true;
            }
        }

        if (host.empty() || user.empty()) {
            std::cerr << colors::RED << "Missing required arguments: --host and --user"
                      << colors::RESET << std::endl;
            print_usage(argv[0]);
            return 1;
        }

        std::string password = get_password("Password: ");
        run_sftp_client(host, port, user, password, verbose);
        return 0;
#endif
    }

    std::cerr << colors::RED << "Unknown command: " << command << colors::RESET << std::endl;
    print_usage(argv[0]);
    return 1;
}
