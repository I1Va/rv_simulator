#pragma once
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "parser.hpp"
#include "cpu.hpp"
#include "memory.hpp"
#include "instruction.hpp"
#include "decoder.hpp"

namespace rv 
{



class Simulator {
    Config config_;

    std::unique_ptr<ICPU> cpu_;
    std::unique_ptr<IMEM> mem_;
public:
    Simulator(const Config &config)
        : config_(config), cpu_(std::make_unique<CPU_RV32I>(config)), mem_(std::make_unique<MEM32>()) {}

    int load_initial_state(const std::string_view init_state_path) {
        std::ifstream file(init_state_path.data());
        if (!file.is_open()) {
            std::cerr << "Error: Could not open state file " << init_state_path << "\n";
            return -1;
        }

        std::string val;
        std::vector<uint64_t> values;
        bool write_pc = true;

        size_t reg_idx = 0;
        while (file >> val) {
            try {
                if (reg_idx == 0 && val == "@") {
                    write_pc = false;   
                } else {
                    values.push_back(static_cast<uint64_t>(std::stoul(val, nullptr, 0)));
                }  
                reg_idx++;
            } catch (...) {
                std::cerr << "Error: Invalid numeric value in state file: " << val << "\n";
                return -1;
            }
        }

        constexpr unsigned state_file_entry_count = integer_register_count + 1;
        if (reg_idx < state_file_entry_count) {
            std::cerr << "Error: State file too short. Expected " << state_file_entry_count
                      << " values, got " << values.size() << "\n";
            return -1;
        }


        if (write_pc) cpu_->set_pc(values[0]);

        for (size_t i = 0; i < integer_register_count; ++i) {
            cpu_->write_reg(i, values[i]);
        }

        return 0;
    }

    int dump_cpu_state(const std::string_view dump_path) {
        std::ofstream file(dump_path.data());
        if (!file.is_open()) {
            std::cerr << "Error: Could not open cpu state dump file " << dump_path << "\n";
            return -1;
        }

        file << "0x" << std::hex << std::setw(hex_digits_per_word) << std::setfill('0') << cpu_->pc() << "\n";
        for (size_t i = 0; i < integer_register_count; i++) {
            file << "0x" << std::hex << std::setw(hex_digits_per_word) << std::setfill('0') << cpu_->read_reg(i) << "\n";
        }

        return 0;
    }

    int load_elf(const std::string_view elf_path) {
        try {
            Parser parser;
            parser.load_elf(elf_path);

            cpu_->set_pc(parser.get_entry_point());

            for (const auto& seg : parser.get_segments()) {
                mem_->add_segment(seg);
            }

            return 0; 
        } 
        catch (const std::exception& e) {
            std::cerr << "Loader Error: " << e.what() << std::endl;
            return 1;
        }
    }

    void init_stack(const std::vector<std::string>& guest_argv) {
        constexpr uint32_t stack_top = 0x80000000;
        constexpr uint32_t stack_size = 1u << 20;
        constexpr uint32_t stack_base = stack_top - stack_size;
        constexpr uint32_t stack_alignment = 16;
        constexpr uint32_t word_size = sizeof(uint32_t);
        constexpr size_t argc_and_argv_terminator_words = 2;

        if (guest_argv.size() > stack_size / word_size - argc_and_argv_terminator_words) {
            throw std::runtime_error("Too many guest arguments for the stack");
        }

        size_t used = (guest_argv.size() + argc_and_argv_terminator_words) * word_size;
        for (const auto& arg : guest_argv) {
            if (arg.size() >= stack_size - used) {
                throw std::runtime_error("Guest arguments exceed the stack size");
            }
            used += arg.size() + 1;
        }

        mem_->add_segment(Parser::SegmentInfo{
            .vaddr = stack_base,
            .memsz = stack_size,
            .filesz = 0,
            .data = {},
            .r = true,
            .w = true,
            .x = false,
        });

        const uint32_t sp = (stack_top - static_cast<uint32_t>(used)) & ~(stack_alignment - 1);
        mem_->write32(sp, static_cast<uint32_t>(guest_argv.size()));

        uint32_t slot = sp + word_size;
        uint32_t cursor = stack_top;
        for (const auto& arg : guest_argv) {
            cursor -= static_cast<uint32_t>(arg.size() + 1);
            mem_->write32(slot, cursor);
            slot += word_size;

            for (size_t i = 0; i < arg.size(); ++i) {
                mem_->write8(cursor + i, static_cast<uint8_t>(arg[i]));
            }
            mem_->write8(cursor + arg.size(), 0);
        }

        mem_->write32(slot, 0);
        cpu_->write_reg(Reg::sp, sp);
    }

    void execute_instr(const Instruction &instruction) {
        cpu_->execute(instruction, *mem_.get());
    }

    void set_pc(const uint64_t pc) { cpu_->set_pc(pc); }
    
    void add_segment
    (
        const Parser::SegmentInfo &segment_info
    ) { mem_->add_segment(segment_info); }

    void run(const size_t steps) {
        for (size_t i = 0; i < steps && cpu_->is_running(); i++) {
            step();
        }
    }

    void continuous_run() {
        while (cpu_->is_running()) {
            step();
        }
    }

    void step() {
        if (!cpu_->is_running()) {
            return;
        }

        const auto address = cpu_->pc();
        try {
            Instruction instruction = cpu_->fetch_and_decode(address, *mem_);
            if (!config_.logs_disabled) cpu_dump();
            cpu_->execute(instruction, *mem_);
        } catch (const IllegalInstruction32PC&) {
            throw;
        } catch (const std::runtime_error& e) {
            throw std::runtime_error(std::format("Execution failed at PC 0x{:08x}: {}", address, e.what()));
        } 
    }

    std::optional<uint32_t> exit_status() const {
        return cpu_->exit_status();
    }

    uint64_t pc() {
       return cpu_->pc();
    }
    
    std::vector<uint64_t> regs() {
        std::vector<uint64_t> regs(integer_register_count);
        for (size_t i = 0; i < integer_register_count; i++) {
            regs[i] = cpu_->read_reg(i);
        }
        return regs;
    }

    void write_reg(const uint64_t idx, const uint64_t value) {
        cpu_->write_reg(idx, value);
    }
    
    uint64_t read_reg(const uint64_t idx) const {
        return cpu_->read_reg(idx);
    }

    void cpu_dump() const {
        cpu_->dump();
    }
    
    void interactive_mode() {
        constexpr size_t command_argument_offset = 2;
        constexpr int default_step_count = 1;
        std::string line;
        if (!config_.logs_disabled) std::cout << "Interactive Mode: type 'h' for help\n";

        while (true) {
            std::cout << "sim> ";
            if (!std::getline(std::cin, line) || line == "q" || line == "exit") break;
            if (line.empty()) continue;

            if (line == "h" || line == "help") {
                if (!config_.logs_disabled) 
                std::cout << "Commands:\n"
                        << "  s [n]       Step n instructions (default 1)\n"
                        << "  r           Dump registers\n"
                        << "  m <addr>    Dump memory at address\n"
                        << "  p <addr>    Set PC to address\n"
                        << "  q           Quit\n";
            } 
            else if (line[0] == 's') {
                try {
                    int steps = default_step_count;
                    if (line.size() > command_argument_offset) steps = std::stoi(line.substr(command_argument_offset));
                    run(steps);
                } catch (const std::exception& e) {
                    std::cerr << "Simulator error: " << e.what() << '\n';
                }
            } 
            else if (line == "r") {
                cpu_dump();
            } 
            else if (line[0] == 'm') {
                try {
                    uint32_t addr = std::stoul(line.substr(command_argument_offset), nullptr, 0);
                    
                    uint32_t word0 = mem_->read32(addr);
                    uint32_t word1 = mem_->read32(addr + sizeof(uint32_t));
        
                    if (!config_.logs_disabled)
                    std::cout << "0x" << std::hex << std::setw(hex_digits_per_word) << std::setfill('0') << addr << ":  "
                            << "0x" << std::setw(hex_digits_per_word) << std::setfill('0') << word1
                            << std::setw(hex_digits_per_word) << std::setfill('0') << word0
                            << std::dec << "\n";
                            
                } catch (const std::exception& e) {
                    std::cout << "Error: " << e.what() << "\n";
                }
            } 
            else if (line[0] == 'p') {
                try {
                    uint32_t addr = std::stoul(line.substr(command_argument_offset), nullptr, 0);
                    cpu_->set_pc(addr);
                    if (!config_.logs_disabled)
                    std::cout << "PC set to: 0x" << std::hex << addr << std::dec << "\n";
                } catch (...) { 
                    if (!config_.logs_disabled)
                    std::cout << "Invalid address format\n"; 
                }
            }

            if (!cpu_->is_running()) break;
        }
    }
};

} // namespace rv 
