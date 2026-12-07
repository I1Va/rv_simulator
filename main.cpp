#include <iostream>
#include <string>
#include <vector>
#include "simulator.hpp"
#include "CLI11.hpp"

std::string get_config_str(rv::Config &config) {
    std::stringstream ss;
    ss << "========================================\n"
        << " Simulation Configuration:\n"
        << "----------------------------------------\n"
        << "  ISA Model    : " << config.isa << "\n"
        << "  ELF Path     : " << (config.elf_path.empty() ? "None" : config.elf_path) << "\n"
        << "  Init State   : " << (config.init_state_path.empty() ? "Disabled" : config.init_state_path) << "\n"
        << "  Step Limit   : " << config.steps << "\n"
        << "  Interactive  : " << config.interactive << "\n"
        << "========================================";
    return ss.str();
}

int main(int argc, char* argv[]) {
    rv::Config config;
    std::vector<std::string> guest_args;
    bool trace = false;
    bool disable_logs = false;
    CLI::App app{"RISC-V RV32I Simulator"};
    app.positionals_at_end();
    app.footer("Place simulator options before the ELF path. All arguments after the ELF path are passed to the guest.");

    app.add_option("elf", config.elf_path, "Path to the target ELF binary")
       ->required()
       ->check(CLI::ExistingFile);
    app.add_option("args", guest_args, "Arguments for the guest program");

    app.add_option("--isa", config.isa, "Set ISA model (default: rv32i)");

    app.add_option("--steps,-s", config.steps, "Number of instructions to execute")
       ->capture_default_str();

    app.add_option("--init_state,-i", config.init_state_path, "Path to initial PC and registers file")
       ->check(CLI::ExistingFile);

    app.add_option("--final_state,-f", config.final_state_path, "Path to final PC and registers file");

    app.add_flag("--interactive", config.interactive, "Enable interactive mode");
    app.add_flag("--trace", trace, "Enable instruction tracing on stderr");
    app.add_flag("--disable-logs", disable_logs, "Disable logs");

    try {
        app.parse(argc, argv);
    } catch (const CLI::ParseError &e) {
        return app.exit(e);
    }

    config.logs_disabled = disable_logs || !(trace || config.interactive);

    try {
        rv::Simulator sim(config);

        if (sim.load_elf(config.elf_path) != 0) {
            return 1;
        }

        guest_args.insert(guest_args.begin(), config.elf_path);
        sim.init_stack(guest_args);

        if (!config.init_state_path.empty()) {
            if (sim.load_initial_state(config.init_state_path) != 0) {
                std::cerr << "Error: Failed to load initial state from " << config.init_state_path << "\n";
                return 1;
            }

            if (!config.logs_disabled)
                std::cerr << "Initial state loaded from: " << config.init_state_path << "\n";
        }

        if (!config.logs_disabled) {
            std::cerr << "Starting simulation: \n" << get_config_str(config) << "\n";
        }   
        
        if (config.interactive) {
            sim.interactive_mode();
        } else {
            if (config.steps < 0) {
                sim.continuous_run();
            } else {
                sim.run(config.steps);
            }
        }

        if (!config.final_state_path.empty()) {
            if (sim.dump_cpu_state(config.final_state_path) != 0) {
                std::cerr << "Error: Failed to write final state to " << config.final_state_path << "\n";
                return 1;
            }
        }
        return static_cast<int>(sim.exit_status().value_or(0) & 0xffu);
    } catch (const std::exception& e) {
        std::cerr << "Simulator error: " << e.what() << "\n";
        return 1;
    }
}
