#include <iostream>
#include <array>
#include <format>
#include <iostream>

#include "RV32I.hpp"
#include "instruction.hpp"

namespace rv
{

std::string get_instr_name(const Instruction &instr) {
    switch (instr.type) {
        // --- Arithmetic R-Type ---
        case InstructionType::ADD:        return "add";
        case InstructionType::SUB:        return "sub";
        case InstructionType::SLL:        return "sll";
        case InstructionType::SLT:        return "slt";
        case InstructionType::SLTU:       return "sltu";
        case InstructionType::XOR:        return "xor";
        case InstructionType::SRL:        return "srl";
        case InstructionType::SRA:        return "sra";
        case InstructionType::OR:         return "or";
        case InstructionType::AND:        return "and";
        case InstructionType::MUL:        return "mul";
        case InstructionType::MULH:       return "mulh";
        case InstructionType::MULHSU:     return "mulhsu";
        case InstructionType::MULHU:      return "mulhu";
        case InstructionType::DIV:        return "div";
        case InstructionType::DIVU:       return "divu";
        case InstructionType::REM:        return "rem";
        case InstructionType::REMU:       return "remu";
        case InstructionType::ANDN:       return "andn";
        case InstructionType::ORN:        return "orn";
        case InstructionType::XNOR:       return "xnor";
        case InstructionType::MIN:        return "min";
        case InstructionType::MINU:       return "minu";
        case InstructionType::MAX:        return "max";
        case InstructionType::MAXU:       return "maxu";
        case InstructionType::ZEXT_H:     return "zext.h";
        case InstructionType::ROL:        return "rol";
        case InstructionType::ROR:        return "ror";

        // --- Arithmetic I-Type ---
        case InstructionType::ADDI:       return "addi";
        case InstructionType::SLTI:       return "slti";
        case InstructionType::SLTIU:      return "sltiu";
        case InstructionType::XORI:       return "xori";
        case InstructionType::ORI:        return "ori";
        case InstructionType::ANDI:       return "andi";
        case InstructionType::SLLI:       return "slli";
        case InstructionType::SRLI:       return "srli";
        case InstructionType::SRAI:       return "srai";
        case InstructionType::CLZ:        return "clz";
        case InstructionType::CTZ:        return "ctz";
        case InstructionType::CPOP:       return "cpop";
        case InstructionType::SEXT_B:     return "sext.b";
        case InstructionType::SEXT_H:     return "sext.h";
        case InstructionType::RORI:       return "rori";
        case InstructionType::ORC_B:      return "orc.b";
        case InstructionType::REV8:       return "rev8";

        // --- Loads & Stores ---
        case InstructionType::LB:         return "lb";
        case InstructionType::LH:         return "lh";
        case InstructionType::LW:         return "lw";
        case InstructionType::LBU:        return "lbu";
        case InstructionType::LHU:        return "lhu";
        case InstructionType::SB:         return "sb";
        case InstructionType::SH:         return "sh";
        case InstructionType::SW:         return "sw";
        case InstructionType::FLW:        return "flw";
        case InstructionType::FSW:        return "fsw";

        // --- Control Flow ---
        case InstructionType::BEQ:        return "beq";
        case InstructionType::BNE:        return "bne";
        case InstructionType::BLT:        return "blt";
        case InstructionType::BGE:        return "bge";
        case InstructionType::BLTU:       return "bltu";
        case InstructionType::BGEU:       return "bgeu";
        case InstructionType::JAL:        return "jal";
        case InstructionType::JALR:       return "jalr";

        // --- Upper Immediates & System ---
        case InstructionType::LUI:        return "lui";
        case InstructionType::AUIPC:      return "auipc";
        case InstructionType::ECALL:      return "ecall";
        case InstructionType::EBREAK:     return "ebreak";
        case InstructionType::CSRRW:      return "csrrw";
        case InstructionType::CSRRS:      return "csrrs";
        case InstructionType::CSRRC:      return "csrrc";
        case InstructionType::CSRRWI:     return "csrrwi";
        case InstructionType::CSRRSI:     return "csrrsi";
        case InstructionType::CSRRCI:     return "csrrci";

        // --- Pseudo Instructions ---
        case InstructionType::LI:         return "li";

        // --- Single-Precision Floating Point ---
        case InstructionType::FMV_X_W:    return "fmv.x.w";
        case InstructionType::FMV_W_X:    return "fmv.w.x";
        case InstructionType::FADD_S:     return "fadd.s";
        case InstructionType::FSUB_S:     return "fsub.s";
        case InstructionType::FMUL_S:     return "fmul.s";
        case InstructionType::FDIV_S:     return "fdiv.s";
        case InstructionType::FSQRT_S:    return "fsqrt.s";
        case InstructionType::FMADD_S:    return "fmadd.s";
        case InstructionType::FMSUB_S:    return "fmsub.s";
        case InstructionType::FNMSUB_S:   return "fnmsub.s";
        case InstructionType::FNMADD_S:   return "fnmadd.s";
        case InstructionType::FSGNJ_S:    return "fsgnj.s";
        case InstructionType::FSGNJN_S:   return "fsgnjn.s";
        case InstructionType::FSGNJX_S:   return "fsgnjx.s";
        case InstructionType::FMIN_S:     return "fmin.s";
        case InstructionType::FMAX_S:     return "fmax.s";
        case InstructionType::FCVT_W_S:   return "fcvt.w.s";
        case InstructionType::FCVT_WU_S:  return "fcvt.wu.s";
        case InstructionType::FCVT_S_W:   return "fcvt.s.w";
        case InstructionType::FCVT_S_WU:  return "fcvt.s.wu";
        case InstructionType::FEQ_S:      return "feq.s";
        case InstructionType::FLT_S:      return "flt.s";
        case InstructionType::FLE_S:      return "fle.s";
        case InstructionType::FCLASS_S:   return "fclass.s";

        default: return "unknown";
    }
}

std::string get_instr_operands(const Instruction &instr) {
    using IT = InstructionType;
    constexpr std::array rounding_modes{"rne", "rtz", "rdn", "rup", "rmm", "reserved", "reserved", "dyn"};
    
    switch (instr.type) {
        // R-Type: rd, rs1, rs2
        case IT::ADD:  case IT::SUB:  case IT::SLL:  case IT::SLT:
        case IT::SLTU: case IT::XOR:  case IT::SRL:  case IT::SRA:
        case IT::OR:   case IT::AND:
        case IT::MUL:  case IT::MULH: case IT::MULHSU: case IT::MULHU:
        case IT::DIV:  case IT::DIVU: case IT::REM:    case IT::REMU:
        case IT::ANDN: case IT::ORN:  case IT::XNOR:   case IT::ROL: case IT::ROR:
        case IT::MIN:  case IT::MINU: case IT::MAX:    case IT::MAXU:
            return std::string(reg_names[instr.rd]) + ", " + reg_names[instr.rs1] + ", " + reg_names[instr.rs2];

        // I-Type: rd, rs1, imm
        case IT::ADDI:  case IT::SLTI: case IT::SLTIU: 
        case IT::XORI:  case IT::ORI:  case IT::ANDI: case IT::LI:
            return std::string(reg_names[instr.rd]) + ", " + reg_names[instr.rs1] + ", " + std::to_string(instr.imm);

        // Shift I-Type: rd, rs1, shamt
        case IT::SLLI:  case IT::SRLI: case IT::SRAI: case IT::RORI:
            return std::string(reg_names[instr.rd]) + ", " + reg_names[instr.rs1] + ", " + std::to_string(instr.shamt);

        case IT::CLZ: case IT::CTZ: case IT::CPOP: case IT::SEXT_B: case IT::SEXT_H:
        case IT::ZEXT_H: case IT::ORC_B: case IT::REV8:
            return std::format("{}, {}", reg_names[instr.rd], reg_names[instr.rs1]);

        case IT::FLW:
            return std::format("f{}, {}({})", instr.rd, instr.imm, reg_names[instr.rs1]);
        case IT::FSW:
            return std::format("f{}, {}({})", instr.rs2, instr.imm, reg_names[instr.rs1]);
        case IT::FMV_X_W: case IT::FCLASS_S:
            return std::format("{}, f{}", reg_names[instr.rd], instr.rs1);
        case IT::FMV_W_X:
            return std::format("f{}, {}", instr.rd, reg_names[instr.rs1]);
        case IT::FADD_S: case IT::FSUB_S: case IT::FMUL_S: case IT::FDIV_S:
            return std::format("f{}, f{}, f{}, {}", instr.rd, instr.rs1, instr.rs2, rounding_modes.at(instr.rm));
        case IT::FSQRT_S:
            return std::format("f{}, f{}, {}", instr.rd, instr.rs1, rounding_modes.at(instr.rm));
        case IT::FMADD_S: case IT::FMSUB_S: case IT::FNMSUB_S: case IT::FNMADD_S:
            return std::format("f{}, f{}, f{}, f{}, {}", instr.rd, instr.rs1, instr.rs2, instr.rs3,
                               rounding_modes.at(instr.rm));
        case IT::FSGNJ_S: case IT::FSGNJN_S: case IT::FSGNJX_S: case IT::FMIN_S: case IT::FMAX_S:
            return std::format("f{}, f{}, f{}", instr.rd, instr.rs1, instr.rs2);
        case IT::FEQ_S: case IT::FLT_S: case IT::FLE_S:
            return std::format("{}, f{}, f{}", reg_names[instr.rd], instr.rs1, instr.rs2);
        case IT::FCVT_W_S: case IT::FCVT_WU_S:
            return std::format("{}, f{}, {}", reg_names[instr.rd], instr.rs1, rounding_modes.at(instr.rm));
        case IT::FCVT_S_W: case IT::FCVT_S_WU:
            return std::format("f{}, {}, {}", instr.rd, reg_names[instr.rs1], rounding_modes.at(instr.rm));
        case IT::CSRRW: case IT::CSRRS: case IT::CSRRC:
            return std::format("{}, {:#05x}, {}", reg_names[instr.rd], instr.csr, reg_names[instr.rs1]);
        case IT::CSRRWI: case IT::CSRRSI: case IT::CSRRCI:
            return std::format("{}, {:#05x}, {}", reg_names[instr.rd], instr.csr, instr.imm);

        // Load-Type: rd, imm(rs1)
        case IT::LB:  case IT::LH:  case IT::LW:  case IT::LBU: case IT::LHU:
            return std::string(reg_names[instr.rd]) + ", " + std::to_string(instr.imm) + "(" + reg_names[instr.rs1] + ")";

        // Store-Type: rs2, imm(rs1)
        case IT::SB:  case IT::SH:  case IT::SW:
            return std::string(reg_names[instr.rs2]) + ", " + std::to_string(instr.imm) + "(" + reg_names[instr.rs1] + ")";

        // Branch-Type: rs1, rs2, imm
        case IT::BEQ:  case IT::BNE:  case IT::BLT: 
        case IT::BGE:  case IT::BLTU: case IT::BGEU:
            return std::string(reg_names[instr.rs1]) + ", " + reg_names[instr.rs2] + ", " + std::to_string(instr.imm);

        // Jump/Upper-Type: rd, imm
        case IT::JAL:   case IT::LUI:  case IT::AUIPC:
            return std::string(reg_names[instr.rd]) + ", " + std::to_string(instr.imm);

        // JALR: rd, imm(rs1)
        case IT::JALR:
            return std::string(reg_names[instr.rd]) + ", " + std::to_string(instr.imm) + "(" + reg_names[instr.rs1] + ")";

        case IT::ECALL: case IT::EBREAK:
            return "";

        default:
            return "unknown";
    }
}


} // namespace rv
