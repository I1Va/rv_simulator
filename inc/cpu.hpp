#pragma once

#include <array>
#include <bit>
#include <cstdint>
#include <cassert>
#include <iomanip>
#include <string>
#include <vector>
#include <iostream>
#include <optional>
#include <sys/syscall.h>

#include "memory.hpp"
#include "decoder.hpp"
#include "instruction.hpp"
#include "floating_point.hpp"
#include "RV32I.hpp"

namespace rv
{

class UnknownSyscall : public std::runtime_error {
public:
    explicit UnknownSyscall(uint32_t syscall_num) 
        : std::runtime_error(std::format("Unknown or unsupported syscall: a7 = {}", syscall_num)),
          syscall_num_(syscall_num) 
    {}

    uint32_t get_syscall_num() const noexcept { return syscall_num_; }

private:
    uint32_t syscall_num_;
};
    

class ICPU {
public:    
    virtual uint64_t read_reg(uint8_t idx) const = 0;
    virtual void write_reg(uint8_t idx, uint64_t val) = 0;
    virtual void set_pc(uint64_t pc) = 0;
    virtual uint64_t pc() const = 0;
    virtual void dump() const = 0;
    virtual void execute(const Instruction &i, IMEM &m) = 0;
    virtual Instruction fetch_and_decode(uint64_t addr, IMEM &mem) const = 0;
    virtual bool is_running() const = 0;
    virtual std::optional<uint32_t> exit_status() const = 0;
    virtual ~ICPU() = default;
};

class CPU_RV32I : public ICPU {
    Config config_;

    uint32_t pc_;
    std::vector<uint32_t> regs_;
    std::array<uint32_t, floating_register_count> fp_regs_{};
    uint32_t fcsr_ = 0;
    std::unique_ptr<IDecoder> decoder_;
    std::optional<uint32_t> exit_status_;

    uint8_t buffer_[BUFSIZ] = {};

public:
    CPU_RV32I(const Config &config): config_(config), pc_(0), regs_(integer_register_count) {
        decoder_ = std::make_unique<Decoder_RV32I>(config_);
    }

    void set_pc(uint64_t pc) override {
        pc_ = static_cast<uint32_t> (pc);
    }

    uint64_t pc() const override {
        return pc_;
    }

    Instruction fetch_and_decode(uint64_t addr, IMEM &mem) const override {
        return decoder_->fetch_and_decode(addr, mem);
    }
    
    uint64_t read_reg(uint8_t idx) const override {
        if (idx == pc_register_index)
            return pc_;
        assert(idx < integer_register_count && "Register index out of range!");
        return regs_[idx];
    }

    void write_reg(uint8_t idx, uint64_t val) override {
        if (idx == pc_register_index) {
            set_pc(val);
            return;
        }
        assert(idx < integer_register_count && "Register index out of range!");
        if (idx == 0) return;
        regs_[idx] = static_cast<uint32_t>(val);
    }

    bool is_running() const override { return !exit_status_.has_value(); }
    std::optional<uint32_t> exit_status() const override { return exit_status_; }

    void dump() const override {
        constexpr unsigned registers_per_trace_row = 4;
        std::cerr << " pc       "
                << std::hex << std::setw(hex_digits_per_word) << std::setfill('0') << pc_
                << std::dec << "\n";

        for (unsigned i = 0; i < integer_register_count; ++i) {
            std::string abi = "x" + std::to_string(i) + "/" + reg_names[i];
            
            std::cerr << " ";

            std::cerr << std::left << std::setw(hex_digits_per_word) << std::setfill(' ') << abi << " ";
            
            std::cerr << std::right << std::hex << std::setw(hex_digits_per_word) << std::setfill('0') << regs_[i];

            if ((i + 1) % registers_per_trace_row == 0) {
                std::cerr << "\n";
            } else {
                std::cerr << " ";
            }
        }
        std::cerr << std::dec << std::setfill(' ');
    }

    void execute(const Instruction &i, IMEM &m) override {
        switch (i.type) {
            case InstructionType::MUL:
            case InstructionType::MULH:
            case InstructionType::MULHSU:
            case InstructionType::MULHU:
            case InstructionType::DIV:
            case InstructionType::DIVU:
            case InstructionType::REM:
            case InstructionType::REMU:
            case InstructionType::ANDN:
            case InstructionType::ORN:
            case InstructionType::XNOR:
            case InstructionType::CLZ:
            case InstructionType::CTZ:
            case InstructionType::CPOP:
            case InstructionType::MIN:
            case InstructionType::MINU:
            case InstructionType::MAX:
            case InstructionType::MAXU:
            case InstructionType::SEXT_B:
            case InstructionType::SEXT_H:
            case InstructionType::ZEXT_H:
            case InstructionType::ROL:
            case InstructionType::ROR:
            case InstructionType::RORI:
            case InstructionType::ORC_B:
            case InstructionType::REV8:
                write_reg(i.rd, integer_extension(i));
                set_pc(pc() + instruction_bytes);
                break;

            case InstructionType::FLW:
                fp_regs_[i.rd] = m.read32(static_cast<uint32_t>(read_reg(i.rs1) + i.imm));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::FSW:
                m.write32(static_cast<uint32_t>(read_reg(i.rs1) + i.imm), fp_regs_[i.rs2]);
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::FMV_X_W:
                write_reg(i.rd, fp_regs_[i.rs1]);
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::FMV_W_X:
                fp_regs_[i.rd] = static_cast<uint32_t>(read_reg(i.rs1));
                set_pc(pc() + instruction_bytes);
                break;

            case InstructionType::FADD_S:
            case InstructionType::FSUB_S:
            case InstructionType::FMUL_S:
            case InstructionType::FDIV_S:
            case InstructionType::FSQRT_S:
            case InstructionType::FMADD_S:
            case InstructionType::FMSUB_S:
            case InstructionType::FNMSUB_S:
            case InstructionType::FNMADD_S:
                store_float_result(i.rd, execute_floating(i.type, rounding_mode(i),
                    fp_regs_[i.rs1], fp_regs_[i.rs2], fp_regs_[i.rs3]));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::FSGNJ_S:
            case InstructionType::FSGNJN_S:
            case InstructionType::FSGNJX_S:
            case InstructionType::FMIN_S:
            case InstructionType::FMAX_S:
                store_float_result(i.rd, execute_floating(i.type, 0,
                    fp_regs_[i.rs1], fp_regs_[i.rs2], 0));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::FCVT_W_S:
            case InstructionType::FCVT_WU_S:
                store_integer_result(i.rd, execute_floating(i.type, rounding_mode(i), fp_regs_[i.rs1], 0, 0));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::FCVT_S_W:
            case InstructionType::FCVT_S_WU:
                store_float_result(i.rd, execute_floating(i.type, rounding_mode(i),
                    static_cast<uint32_t>(read_reg(i.rs1)), 0, 0));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::FEQ_S:
            case InstructionType::FLT_S:
            case InstructionType::FLE_S:
            case InstructionType::FCLASS_S:
                store_integer_result(i.rd, execute_floating(i.type, 0,
                    fp_regs_[i.rs1], fp_regs_[i.rs2], 0));
                set_pc(pc() + instruction_bytes);
                break;

            case InstructionType::CSRRW:
            case InstructionType::CSRRS:
            case InstructionType::CSRRC:
            case InstructionType::CSRRWI:
            case InstructionType::CSRRSI:
            case InstructionType::CSRRCI:
                execute_csr(i);
                set_pc(pc() + instruction_bytes);
                break;

            // --- Arithmetic R-Type ---
            case InstructionType::ADD:
                write_reg(i.rd, read_reg(i.rs1) + read_reg(i.rs2));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::SUB:
                write_reg(i.rd, read_reg(i.rs1) - read_reg(i.rs2));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::SLL:
                write_reg(i.rd, read_reg(i.rs1) << (read_reg(i.rs2) & shift_amount_mask));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::SLT:
                write_reg(i.rd, (int32_t)read_reg(i.rs1) < (int32_t)read_reg(i.rs2) ? 1 : 0);
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::SLTU:
                write_reg(i.rd, read_reg(i.rs1) < read_reg(i.rs2) ? 1 : 0);
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::XOR:
                write_reg(i.rd, read_reg(i.rs1) ^ read_reg(i.rs2));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::SRL:
                write_reg(i.rd, read_reg(i.rs1) >> (read_reg(i.rs2) & shift_amount_mask));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::SRA:
                write_reg(i.rd, (uint32_t)((int32_t)read_reg(i.rs1) >> (read_reg(i.rs2) & shift_amount_mask)));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::OR:
                write_reg(i.rd, read_reg(i.rs1) | read_reg(i.rs2));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::AND:
                write_reg(i.rd, read_reg(i.rs1) & read_reg(i.rs2));
                set_pc(pc() + instruction_bytes);
                break;

            // --- Arithmetic I-Type ---
            case InstructionType::ADDI:
                write_reg(i.rd, read_reg(i.rs1) + i.imm);
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::SLTI:
                write_reg(i.rd, (int32_t)read_reg(i.rs1) < i.imm ? 1 : 0);
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::SLTIU:
                write_reg(i.rd, read_reg(i.rs1) < (uint32_t)i.imm ? 1 : 0);
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::XORI:
                write_reg(i.rd, read_reg(i.rs1) ^ (uint32_t)i.imm);
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::ORI:
                write_reg(i.rd, read_reg(i.rs1) | (uint32_t)i.imm);
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::ANDI:
                write_reg(i.rd, read_reg(i.rs1) & (uint32_t)i.imm);
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::SLLI:
                write_reg(i.rd, read_reg(i.rs1) << (i.shamt & shift_amount_mask));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::SRLI:
                write_reg(i.rd, read_reg(i.rs1) >> (i.shamt & shift_amount_mask));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::SRAI:
                write_reg(i.rd, (uint32_t)((int32_t)read_reg(i.rs1) >> (i.shamt & shift_amount_mask)));
                set_pc(pc() + instruction_bytes);
                break;

            // --- Memory Operations ---
            case InstructionType::LB:
                write_reg(i.rd, (int32_t)(int8_t)m.read8(read_reg(i.rs1) + i.imm));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::LH:
                write_reg(i.rd, (int32_t)(int16_t)m.read16(read_reg(i.rs1) + i.imm));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::LW:
                write_reg(i.rd, m.read32(read_reg(i.rs1) + i.imm));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::LBU:
                write_reg(i.rd, (uint32_t)m.read8(read_reg(i.rs1) + i.imm));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::LHU:
                write_reg(i.rd, (uint32_t)m.read16(read_reg(i.rs1) + i.imm));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::SB:
                m.write8(read_reg(i.rs1) + i.imm, (uint8_t)read_reg(i.rs2));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::SH:
                m.write16(read_reg(i.rs1) + i.imm, (uint16_t)read_reg(i.rs2));
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::SW:
                m.write32(read_reg(i.rs1) + i.imm, read_reg(i.rs2));
                set_pc(pc() + instruction_bytes);
                break;

            // --- Control Flow ---
            case InstructionType::BEQ:
                set_pc(pc() + (read_reg(i.rs1) == read_reg(i.rs2) ? i.imm : instruction_bytes));
                break;
            case InstructionType::BNE:
                set_pc(pc() + (read_reg(i.rs1) != read_reg(i.rs2) ? i.imm : instruction_bytes));
                break;
            case InstructionType::BLT:
                set_pc(pc() + ((int32_t)read_reg(i.rs1) < (int32_t)read_reg(i.rs2) ? i.imm : instruction_bytes));
                break;
            case InstructionType::BGE:
                set_pc(pc() + ((int32_t)read_reg(i.rs1) >= (int32_t)read_reg(i.rs2) ? i.imm : instruction_bytes));
                break;
            case InstructionType::BLTU:
                set_pc(pc() + (read_reg(i.rs1) < read_reg(i.rs2) ? i.imm : instruction_bytes));
                break;
            case InstructionType::BGEU:
                set_pc(pc() + (read_reg(i.rs1) >= read_reg(i.rs2) ? i.imm : instruction_bytes));
                break;
            case InstructionType::JAL:
                write_reg(i.rd, pc() + instruction_bytes);
                set_pc(pc() + i.imm);
                break;
            case InstructionType::JALR: {
                constexpr uint32_t jalr_ignored_low_bit = 1u;
                uint32_t target = (read_reg(i.rs1) + i.imm) & ~jalr_ignored_low_bit;
                write_reg(i.rd, pc() + instruction_bytes);
                set_pc(target);
                break;
            }

            // --- Upper Immediates & Pseudo ---
            case InstructionType::LUI:
                write_reg(i.rd, (uint32_t)i.imm);
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::AUIPC:
                write_reg(i.rd, (uint32_t)pc() + (uint32_t)i.imm);
                set_pc(pc() + instruction_bytes);
                break;
            case InstructionType::LI:
                write_reg(i.rd, (uint32_t)i.imm);
                set_pc(pc() + instruction_bytes);
                break;

            case InstructionType::ECALL:
                {
                uint32_t syscall_num = read_reg(Reg::a7); 
                switch (syscall_num) {
                    case syscall_read:
                        handle_read(m);
                        break;
                    case syscall_write:
                        handle_write(m);
                        break;
                    case syscall_exit:
                        handle_exit();
                        break;
                    default:
                        throw UnknownSyscall(syscall_num);
                }
                set_pc(pc() + instruction_bytes);
                break;
                }
            
            case InstructionType::EBREAK: // TODO BREAK
                set_pc(pc() + instruction_bytes);
                break;
            
            case InstructionType::FENCE:
            case InstructionType::FENCE_I:
                // nop
                set_pc(pc() + instruction_bytes);
                break;


            default:
                throw std::runtime_error(std::format(
                    "CPU_RV32I::execute unknown instruction type {}", 
                    static_cast<int>(i.type)
                ));
        }
    }

private:
    uint32_t integer_extension(const Instruction& i) const {
        using IT = InstructionType;
        const auto lhs = static_cast<uint32_t>(read_reg(i.rs1));
        const auto rhs = static_cast<uint32_t>(read_reg(i.rs2));
        const int64_t signed_lhs = std::bit_cast<int32_t>(lhs);
        const int64_t signed_rhs = std::bit_cast<int32_t>(rhs);

        switch (i.type) {
            case IT::MUL: return lhs * rhs;
            case IT::MULH: return static_cast<uint64_t>(signed_lhs * signed_rhs) >> rv32_word_bits;
            case IT::MULHSU: return static_cast<uint64_t>(signed_lhs * static_cast<int64_t>(rhs)) >> rv32_word_bits;
            case IT::MULHU: return (static_cast<uint64_t>(lhs) * rhs) >> rv32_word_bits;
            case IT::DIV: return rhs == 0 ? UINT32_MAX : static_cast<uint32_t>(signed_lhs / signed_rhs);
            case IT::DIVU: return rhs == 0 ? UINT32_MAX : lhs / rhs;
            case IT::REM: return rhs == 0 ? lhs : static_cast<uint32_t>(signed_lhs % signed_rhs);
            case IT::REMU: return rhs == 0 ? lhs : lhs % rhs;
            case IT::ANDN: return lhs & ~rhs;
            case IT::ORN: return lhs | ~rhs;
            case IT::XNOR: return ~(lhs ^ rhs);
            case IT::CLZ: return std::countl_zero(lhs);
            case IT::CTZ: return std::countr_zero(lhs);
            case IT::CPOP: return std::popcount(lhs);
            case IT::MIN: return signed_lhs < signed_rhs ? lhs : rhs;
            case IT::MINU: return std::min(lhs, rhs);
            case IT::MAX: return signed_lhs > signed_rhs ? lhs : rhs;
            case IT::MAXU: return std::max(lhs, rhs);
            case IT::SEXT_B: return static_cast<int8_t>(lhs);
            case IT::SEXT_H: return static_cast<int16_t>(lhs);
            case IT::ZEXT_H: return static_cast<uint16_t>(lhs);
            case IT::ROL: return std::rotl(lhs, rhs & shift_amount_mask);
            case IT::ROR: return std::rotr(lhs, rhs & shift_amount_mask);
            case IT::RORI: return std::rotr(lhs, i.shamt);
            case IT::ORC_B: {
                uint32_t result = 0;
                for (unsigned shift = 0; shift < rv32_word_bits; shift += byte_bits) {
                    const uint32_t mask = byte_mask << shift;
                    if ((lhs & mask) != 0) result |= mask;
                }
                return result;
            }
            case IT::REV8:
                return (lhs >> (rv32_word_bits - byte_bits)) | ((lhs >> byte_bits) & (byte_mask << byte_bits)) |
                       ((lhs << byte_bits) & (byte_mask << (2 * byte_bits))) | (lhs << (rv32_word_bits - byte_bits));
            default: throw std::runtime_error("Invalid integer extension instruction");
        }
    }

    uint8_t rounding_mode(const Instruction& i) const {
        const auto mode = i.rm == fp_dynamic_rounding ? static_cast<uint8_t>((fcsr_ >> fp_rounding_mode_shift) & fp_rounding_mode_mask) : i.rm;
        if (mode > fp_max_static_rounding) throw std::runtime_error("Invalid floating-point rounding mode");
        return mode;
    }

    void store_float_result(uint8_t rd, FloatingResult result) {
        fp_regs_[rd] = result.bits;
        fcsr_ |= result.flags;
    }

    void store_integer_result(uint8_t rd, FloatingResult result) {
        write_reg(rd, result.bits);
        fcsr_ |= result.flags;
    }

    void execute_csr(const Instruction& i) {
        using IT = InstructionType;
        uint32_t mask;
        unsigned shift = 0;
        switch (i.csr) {
            case csr_fflags: mask = fp_flags_mask; break;
            case csr_frm: mask = fp_rounding_mode_mask; shift = fp_rounding_mode_shift; break;
            case csr_fcsr: mask = fp_control_status_mask; break;
            default: throw std::runtime_error(std::format("Unsupported CSR: {:#05x}", i.csr));
        }

        const uint32_t old = (fcsr_ >> shift) & mask;
        const bool immediate = i.type == IT::CSRRWI || i.type == IT::CSRRSI || i.type == IT::CSRRCI;
        const uint32_t source = immediate ? static_cast<uint32_t>(i.imm) : static_cast<uint32_t>(read_reg(i.rs1));
        uint32_t value = old;
        switch (i.type) {
            case IT::CSRRW: case IT::CSRRWI: value = source; break;
            case IT::CSRRS: case IT::CSRRSI: value = old | source; break;
            case IT::CSRRC: case IT::CSRRCI: value = old & ~source; break;
            default: throw std::runtime_error("Invalid CSR instruction");
        }
        fcsr_ = (fcsr_ & ~(mask << shift)) | ((value & mask) << shift);
        write_reg(i.rd, old);
    }

    void handle_read(IMEM &mem) {
        uint64_t fd        = read_reg(Reg::a0);
        uint64_t vaddr     = read_reg(Reg::a1);
        uint64_t total_max = read_reg(Reg::a2);
        uint64_t total_read = 0;

        while (total_read < total_max) {
            uint64_t remaining = total_max - total_read;
            uint64_t chunk_size = std::min(remaining, (uint64_t)sizeof(buffer_));

            long ret;
            asm volatile (
                "syscall;"
                : "=a"(ret)
                : "0"(SYS_read), "D"(fd), "S"(buffer_), "d"(chunk_size)
                : "rcx", "r11", "memory"
            );

            if (ret < 0) {
                if (total_read == 0) write_reg(Reg::a0, static_cast<uint64_t>(ret));
                else write_reg(Reg::a0, total_read);
                return;
            }
            
            if (ret == 0) break;

            for (long i = 0; i < ret; ++i) {
                mem.write8(vaddr + total_read + i, buffer_[i]);
            }

            total_read += ret;

            if (ret < (long)chunk_size) break;
        }

        write_reg(Reg::a0, total_read);
    }

    void handle_write(IMEM &mem) {
        uint64_t fd      = read_reg(Reg::a0);
        uint64_t vaddr   = read_reg(Reg::a1);
        uint64_t total_n = read_reg(Reg::a2);

        uint64_t total_written = 0;
        while (total_written < total_n) {
            uint64_t chunk_size = std::min(total_n - total_written, sizeof(buffer_) / sizeof(uint8_t));
            
            for (uint64_t i = 0; i < chunk_size; ++i) {
                buffer_[i] = mem.read8(vaddr + total_written + i);
            }

            long ret;
            asm volatile (
                "syscall;"
                : "=a"(ret)
                : "0"(SYS_write), "D"(fd), "S"(buffer_), "d"(chunk_size)
                : "rcx", "r11", "memory"
            );

            if (ret < 0) {
                write_reg(Reg::a0, static_cast<uint64_t>(ret));
                return;
            }
            
            total_written += ret;
            if (ret < (long)chunk_size) break; // Partial write
        }
        write_reg(Reg::a0, total_written);
    }

    void handle_exit() {
        exit_status_ = static_cast<uint32_t>(read_reg(Reg::a0));
        if (!config_.logs_disabled)
            std::cerr << "[SIMULATOR] Program exited with status code: " << *exit_status_ << "\n";
    }           
};


} // namespace rv
