#pragma once

#include "instruction.hpp"
#include "cpu.hpp"
#include "memory.hpp"

namespace rv
{

class IllegalInstruction32 : public std::runtime_error {
    uint32_t bits_;
public:
    IllegalInstruction32(uint32_t bits)
        : std::runtime_error(std::format(
            "Illegal Instruction: 0x{:08x}", 
            bits)), 
          bits_(bits) {}

    uint32_t bits() const { return bits_; }
};


class IllegalInstruction32PC : public std::runtime_error {
    uint32_t bits_;
    uint64_t pc_;

public:
    IllegalInstruction32PC(uint32_t bits, uint64_t pc)
        : std::runtime_error(std::format(
            "Illegal Instruction: 0x{:08x} at PC 0x{:016x}", 
            bits, pc)), 
          bits_(bits), pc_(pc) {}

    uint32_t bits() const { return bits_; }
    uint64_t pc() const { return pc_; }
};




struct IDecoder {
    virtual ~IDecoder() = default;
    virtual Instruction fetch_and_decode(uint64_t addr, IMEM &mem) const = 0;
};

class Decoder_RV32I : public IDecoder {
    Config config_;
public:
    Decoder_RV32I(const Config &config): config_(config) {}

    Instruction decode32(uint32_t bits) const {
        uint8_t opcode = bits & 0x7F;

        switch (opcode) {
            case 0x33: return decode_R(bits);
            case 0x13: return decode_I_arithmetic(bits);
            case 0x03: return decode_I_load(bits);
            case 0x07: case 0x27: return decode_fp_memory(bits, opcode);
            case 0x67: return decode_I_jalr(bits);
            case 0x23: return decode_S(bits);
            case 0x63: return decode_B(bits);
            case 0x37: return decode_U(bits, true);
            case 0x17: return decode_U(bits, false); 
            case 0x6F: return decode_J(bits);
            case 0x43: case 0x47: case 0x4B: case 0x4F: return decode_fused(bits, opcode);
            case 0x53: return decode_fp(bits);
            case 0xF:  return decode_MiscMem(bits);
            case 0x73: return decode_System(bits);
            default: throw IllegalInstruction32(bits);
        }
    }

    Instruction fetch_and_decode(uint64_t addr, IMEM &mem) const override {
        if (addr % 4 != 0) throw InstructionAddressMisaligned(addr);
        uint32_t instr_bits = 0;
        
        try {
            instr_bits = mem.read_instr32(addr); // fetch
        } catch (const PageFault& e) {
            throw; 
        }  

        try {
            Instruction instruction = decode32(instr_bits);
            if (!config_.logs_disabled) {
                std::cerr << "----------------\n";
                std::cerr << "IN: \n";
                std::cerr << "0x" << std::hex << std::setw(8) << std::setfill('0') << addr << ":  "
                        << std::setw(8) << instr_bits << "      " 
                        << std::left << std::setw(24) << std::setfill(' ') << get_instr_name(instruction) 
                        << get_instr_operands(instruction) << "\n\n";
            }
            return instruction;
        } catch (const IllegalInstruction32& e) {
            throw IllegalInstruction32PC(e.bits(), addr); 
        }   
    }

private:
    // R-Type: [funct7][rs2][rs1][funct3][rd][opcode]
    Instruction decode_R(uint32_t b) const {
        uint8_t rd = (b >> 7) & 0x1F, rs1 = (b >> 15) & 0x1F, rs2 = (b >> 20) & 0x1F;
        uint8_t f3 = (b >> 12) & 0x7, f7 = (b >> 25) & 0x7F;

        if (f7 == 0x00) {
            switch (f3) {
                case 0x0: return Instruction(ADD(rd, rs1, rs2));
                case 0x1: return Instruction(SLL(rd, rs1, rs2));
                case 0x2: return Instruction(SLT(rd, rs1, rs2));
                case 0x3: return Instruction(SLTU(rd, rs1, rs2));
                case 0x4: return Instruction(XOR(rd, rs1, rs2));
                case 0x5: return Instruction(SRL(rd, rs1, rs2));
                case 0x6: return Instruction(OR(rd, rs1, rs2));
                case 0x7: return Instruction(AND(rd, rs1, rs2));
            }
        }
        using IT = InstructionType;
        const auto operation = [&](IT type) {
            return Instruction{.type = type, .rd = rd, .rs1 = rs1, .rs2 = rs2};
        };
        switch (f7) {
            case 0x01: {
                constexpr IT types[] = {IT::MUL, IT::MULH, IT::MULHSU, IT::MULHU,
                                        IT::DIV, IT::DIVU, IT::REM, IT::REMU};
                return operation(types[f3]);
            }
            case 0x04:
                if (f3 == 4 && rs2 == 0) return operation(IT::ZEXT_H);
                break;
            case 0x05: {
                constexpr IT types[] = {IT::MIN, IT::MINU, IT::MAX, IT::MAXU};
                if (f3 >= 4) return operation(types[f3 - 4]);
                break;
            }
            case 0x20:
                if (f3 == 0) return SUB(rd, rs1, rs2);
                if (f3 == 4) return operation(IT::XNOR);
                if (f3 == 5) return SRA(rd, rs1, rs2);
                if (f3 == 6) return operation(IT::ORN);
                if (f3 == 7) return operation(IT::ANDN);
                break;
            case 0x30:
                if (f3 == 1) return operation(IT::ROL);
                if (f3 == 5) return operation(IT::ROR);
                break;
        }
        throw IllegalInstruction32(b);
    }

    // I-Type: [imm][rs1][funct3][rd][opcode]
    Instruction decode_I_arithmetic(uint32_t b) const {
        uint8_t rd = (b >> 7) & 0x1F, rs1 = (b >> 15) & 0x1F, f3 = (b >> 12) & 0x7;
        int32_t imm = static_cast<int32_t>(b) >> 20;
        uint8_t shamt = (b >> 20) & 0x1F;
        uint8_t f7 = b >> 25;

        using IT = InstructionType;
        const auto unary = [&](IT type) { return Instruction{.type = type, .rd = rd, .rs1 = rs1}; };

        switch (f3) {
            case 0x0: return (rs1 == 0) ? Instruction(LI(rd, imm)) : Instruction(ADDI(rd, rs1, imm));
            case 0x2: return Instruction(SLTI(rd, rs1, imm));
            case 0x3: return Instruction(SLTIU(rd, rs1, imm));
            case 0x4: return Instruction(XORI(rd, rs1, imm));
            case 0x6: return Instruction(ORI(rd, rs1, imm));
            case 0x7: return Instruction(ANDI(rd, rs1, imm));
            case 0x1:
                if (f7 == 0x00) return SLLI(rd, rs1, shamt);
                switch (b >> 20) {
                    case 0x600: return unary(IT::CLZ);
                    case 0x601: return unary(IT::CTZ);
                    case 0x602: return unary(IT::CPOP);
                    case 0x604: return unary(IT::SEXT_B);
                    case 0x605: return unary(IT::SEXT_H);
                }
                break;
            case 0x5:
                if (f7 == 0x00) return SRLI(rd, rs1, shamt);
                if (f7 == 0x20) return SRAI(rd, rs1, shamt);
                if (f7 == 0x30) return Instruction{.type = IT::RORI, .rd = rd, .rs1 = rs1, .shamt = shamt};
                if ((b >> 20) == 0x287) return unary(IT::ORC_B);
                if ((b >> 20) == 0x698) return unary(IT::REV8);
                break;
        }
        throw IllegalInstruction32(b);
    }

    Instruction decode_I_load(uint32_t b) const {
        uint8_t rd = (b >> 7) & 0x1F, rs1 = (b >> 15) & 0x1F, f3 = (b >> 12) & 0x7;
        int32_t imm = static_cast<int32_t>(b) >> 20;
        switch (f3) {
            case 0x0: return Instruction(LB(rd, rs1, imm));
            case 0x1: return Instruction(LH(rd, rs1, imm));
            case 0x2: return Instruction(LW(rd, rs1, imm));
            case 0x4: return Instruction(LBU(rd, rs1, imm));
            case 0x5: return Instruction(LHU(rd, rs1, imm));
        }
        throw IllegalInstruction32(b);
    }

    // S-Type: [imm11:5][rs2][rs1][funct3][imm4:0][opcode]
    Instruction decode_S(uint32_t b) const {
        uint8_t rs1 = (b >> 15) & 0x1F, rs2 = (b >> 20) & 0x1F, f3 = (b >> 12) & 0x7;
        int32_t imm = ((static_cast<int32_t>(b) >> 25) << 5) | ((b >> 7) & 0x1F);
        switch (f3) {
            case 0x0: return Instruction(SB(rs1, rs2, imm));
            case 0x1: return Instruction(SH(rs1, rs2, imm));
            case 0x2: return Instruction(SW(rs1, rs2, imm));
        }
        throw IllegalInstruction32(b);
    }

    // B-Type: [imm12][imm10:5][rs2][rs1][funct3][imm4:1][imm11][opcode]
    Instruction decode_B(uint32_t b) const {
        uint8_t rs1 = (b >> 15) & 0x1F, rs2 = (b >> 20) & 0x1F, f3 = (b >> 12) & 0x7;
        int32_t imm = ((static_cast<int32_t>(b) >> 31) << 12) | (((b >> 7) & 1) << 11) |
                      (((b >> 25) & 0x3F) << 5) | (((b >> 8) & 0xF) << 1);
        switch (f3) {
            case 0x0: return Instruction(BEQ(rs1, rs2, imm));
            case 0x1: return Instruction(BNE(rs1, rs2, imm));
            case 0x4: return Instruction(BLT(rs1, rs2, imm));
            case 0x5: return Instruction(BGE(rs1, rs2, imm));
            case 0x6: return Instruction(BLTU(rs1, rs2, imm));
            case 0x7: return Instruction(BGEU(rs1, rs2, imm));
        }
        throw IllegalInstruction32(b);
    }

    Instruction decode_U(uint32_t b, bool is_lui) const {
        uint8_t rd = (b >> 7) & 0x1F;
        int32_t imm = static_cast<int32_t>(b & 0xFFFFF000);
        return is_lui ? Instruction(LUI(rd, imm)) : Instruction(AUIPC(rd, imm));
    }

    Instruction decode_J(uint32_t b) const {
        uint8_t rd = (b >> 7) & 0x1F;
        int32_t imm = ((static_cast<int32_t>(b) >> 31) << 20) | (((b >> 12) & 0xFF) << 12) |
                      (((b >> 20) & 1) << 11) | (((b >> 21) & 0x3FF) << 1);
        return Instruction(JAL(rd, imm));
    }

    Instruction decode_I_jalr(uint32_t b) const {
        uint8_t rd = (b >> 7) & 0x1F, rs1 = (b >> 15) & 0x1F;
        int32_t imm = static_cast<int32_t>(b) >> 20;
        return Instruction(JALR(rd, rs1, imm));
    }

    static Instruction decode_fp_memory(uint32_t bits, uint8_t opcode) {
        using IT = InstructionType;
        if (((bits >> 12) & 7) != 2) throw IllegalInstruction32(bits);
        const auto rd = static_cast<uint8_t>((bits >> 7) & 31);
        const auto rs1 = static_cast<uint8_t>((bits >> 15) & 31);
        if (opcode == 0x07) {
            return Instruction{.type = IT::FLW, .rd = rd, .rs1 = rs1,
                               .imm = static_cast<int32_t>(bits) >> 20};
        }
        const auto rs2 = static_cast<uint8_t>((bits >> 20) & 31);
        const auto imm = (static_cast<int32_t>(bits) >> 25) * 32 + rd;
        return Instruction{.type = IT::FSW, .rs1 = rs1, .rs2 = rs2, .imm = imm};
    }

    static uint8_t decode_rounding_mode(uint32_t bits) {
        const uint8_t rm = (bits >> 12) & 7;
        if (rm == 5 || rm == 6) throw IllegalInstruction32(bits);
        return rm;
    }

    static Instruction decode_fused(uint32_t bits, uint8_t opcode) {
        using IT = InstructionType;
        if (((bits >> 25) & 3) != 0) throw IllegalInstruction32(bits);
        constexpr IT types[] = {IT::FMADD_S, IT::FMSUB_S, IT::FNMSUB_S, IT::FNMADD_S};
        return Instruction{.type = types[(opcode - 0x43) / 4],
                           .rd = static_cast<uint8_t>((bits >> 7) & 31),
                           .rs1 = static_cast<uint8_t>((bits >> 15) & 31),
                           .rs2 = static_cast<uint8_t>((bits >> 20) & 31),
                           .rs3 = static_cast<uint8_t>(bits >> 27), .rm = decode_rounding_mode(bits)};
    }

    static Instruction decode_fp(uint32_t bits) {
        using IT = InstructionType;
        const auto rd = static_cast<uint8_t>((bits >> 7) & 31);
        const auto rs1 = static_cast<uint8_t>((bits >> 15) & 31);
        const auto rs2 = static_cast<uint8_t>((bits >> 20) & 31);
        const uint8_t funct3 = (bits >> 12) & 7;

        const auto rounded = [&](IT type, uint8_t source2 = 0) {
            return Instruction{.type = type, .rd = rd, .rs1 = rs1, .rs2 = source2,
                               .rm = decode_rounding_mode(bits)};
        };
        const auto operation = [&](IT type) {
            return Instruction{.type = type, .rd = rd, .rs1 = rs1, .rs2 = rs2};
        };

        switch (bits >> 25) {
            case 0x00: return rounded(IT::FADD_S, rs2);
            case 0x04: return rounded(IT::FSUB_S, rs2);
            case 0x08: return rounded(IT::FMUL_S, rs2);
            case 0x0C: return rounded(IT::FDIV_S, rs2);
            case 0x10: {
                constexpr IT types[] = {IT::FSGNJ_S, IT::FSGNJN_S, IT::FSGNJX_S};
                if (funct3 < 3) return operation(types[funct3]);
                break;
            }
            case 0x14:
                if (funct3 < 2) return operation(funct3 == 0 ? IT::FMIN_S : IT::FMAX_S);
                break;
            case 0x2C:
                if (rs2 == 0) return rounded(IT::FSQRT_S);
                break;
            case 0x50: {
                constexpr IT types[] = {IT::FLE_S, IT::FLT_S, IT::FEQ_S};
                if (funct3 < 3) return operation(types[funct3]);
                break;
            }
            case 0x60:
                if (rs2 < 2) return rounded(rs2 == 0 ? IT::FCVT_W_S : IT::FCVT_WU_S);
                break;
            case 0x68:
                if (rs2 < 2) return rounded(rs2 == 0 ? IT::FCVT_S_W : IT::FCVT_S_WU);
                break;
            case 0x70:
                if (rs2 == 0 && funct3 < 2) return operation(funct3 == 0 ? IT::FMV_X_W : IT::FCLASS_S);
                break;
            case 0x78:
                if (rs2 == 0 && funct3 == 0) return operation(IT::FMV_W_X);
                break;
        }
        throw IllegalInstruction32(bits);
    }

    Instruction decode_System(uint32_t b) const {
        uint32_t funct12 = (b >> 20) & 0xFFF;
        uint32_t funct3  = (b >> 12) & 0x7;
        if (funct3 == 0) {
            if (funct12 == 0x000) return Instruction(ECALL());
            if (funct12 == 0x001) return Instruction(EBREAK());
        }
        if ((funct3 & 3) != 0) {
            using IT = InstructionType;
            constexpr IT registers[] = {IT::CSRRW, IT::CSRRS, IT::CSRRC};
            constexpr IT immediates[] = {IT::CSRRWI, IT::CSRRSI, IT::CSRRCI};
            const bool immediate = (funct3 & 4) != 0;
            const auto type = (immediate ? immediates : registers)[(funct3 & 3) - 1];
            const auto source = static_cast<uint8_t>((b >> 15) & 0x1F);
            return Instruction{.type = type, .rd = static_cast<uint8_t>((b >> 7) & 0x1F),
                               .rs1 = immediate ? uint8_t{0} : source, .imm = immediate ? source : 0,
                               .csr = static_cast<uint16_t>(funct12)};
        }

        throw IllegalInstruction32(b);
    }
    Instruction decode_MiscMem(uint32_t b) const {
        uint32_t funct3 = (b >> 12) & 0x7;

        switch (funct3) {
            case 0x0: return Instruction(FENCE()); 
            case 0x1: return Instruction(FENCE_I());
            default: throw IllegalInstruction32(b);
        }
    }

};

} // namespace rv

