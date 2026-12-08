#pragma once

#include <iterator>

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
        uint8_t opcode = bits & opcode_mask;

        switch (opcode) {
            case op_integer_register: return decode_R(bits);
            case op_integer_immediate: return decode_I_arithmetic(bits);
            case op_integer_load: return decode_I_load(bits);
            case op_floating_load: case op_floating_store: return decode_fp_memory(bits, opcode);
            case op_jump_register: return decode_I_jalr(bits);
            case op_integer_store: return decode_S(bits);
            case op_branch: return decode_B(bits);
            case op_load_upper: return decode_U(bits, true);
            case op_add_upper_to_pc: return decode_U(bits, false);
            case op_jump: return decode_J(bits);
            case op_fmadd: case op_fmsub: case op_fnmsub: case op_fnmadd: return decode_fused(bits, opcode);
            case op_floating_operation: return decode_fp(bits);
            case op_memory_order:  return decode_MiscMem(bits);
            case op_system: return decode_System(bits);
            default: throw IllegalInstruction32(bits);
        }
    }

    Instruction fetch_and_decode(uint64_t addr, IMEM &mem) const override {
        if (addr % instruction_alignment != 0) throw InstructionAddressMisaligned(addr);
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
                std::cerr << "0x" << std::hex << std::setw(hex_digits_per_word) << std::setfill('0') << addr << ":  "
                        << std::setw(hex_digits_per_word) << instr_bits << "      "
                        << std::left << std::setw(trace_mnemonic_width) << std::setfill(' ') << get_instr_name(instruction)
                        << get_instr_operands(instruction) << "\n\n";
            }
            return instruction;
        } catch (const IllegalInstruction32& e) {
            throw IllegalInstruction32PC(e.bits(), addr); 
        }   
    }

private:
    static constexpr unsigned rd_shift = 7;
    static constexpr unsigned funct3_shift = 12;
    static constexpr unsigned rs1_shift = 15;
    static constexpr unsigned rs2_shift = 20;
    static constexpr unsigned funct7_shift = 25;
    static constexpr unsigned rs3_shift = 27;
    static constexpr unsigned sign_bit = rv32_word_bits - 1;
    static constexpr unsigned register_index_mask = integer_register_count - 1;
    static constexpr unsigned funct3_mask = 0x7;
    static constexpr unsigned funct7_mask = 0x7f;
    static constexpr unsigned opcode_mask = 0x7f;
    static constexpr unsigned system_immediate_mask = 0xfff;
    static constexpr unsigned upper_immediate_mask = 0xfffff000;
    static constexpr unsigned store_immediate_low_bits = 5;
    static constexpr unsigned zext_halfword_funct3 = 4;
    static constexpr unsigned min_max_first_funct3 = 4;
    static constexpr unsigned fp_format_mask = 0b11;
    static constexpr unsigned fp_format_single = 0;
    static constexpr unsigned fp_integer_signed = 0;
    static constexpr unsigned fp_integer_unsigned = 1;
    static constexpr unsigned fp_move = 0;
    static constexpr unsigned fp_classify = 1;
    static constexpr unsigned fp_minimum = 0;
    static constexpr unsigned fp_maximum = 1;
    static constexpr unsigned system_environment = 0;
    static constexpr unsigned system_ecall = 0;
    static constexpr unsigned system_ebreak = 1;
    static constexpr unsigned csr_operation_mask = 0b011;
    static constexpr unsigned csr_immediate_bit = 0b100;
    static constexpr unsigned csr_write_operation = 1;
    static constexpr unsigned fence_data = 0;
    static constexpr unsigned fence_instruction = 1;
    static constexpr unsigned trace_mnemonic_width = 24;

    enum Opcode : uint8_t {
        op_integer_register = 0x33,
        op_integer_immediate = 0x13,
        op_integer_load = 0x03,
        op_floating_load = 0x07,
        op_floating_store = 0x27,
        op_jump_register = 0x67,
        op_integer_store = 0x23,
        op_branch = 0x63,
        op_load_upper = 0x37,
        op_add_upper_to_pc = 0x17,
        op_jump = 0x6F,
        op_fmadd = 0x43,
        op_fmsub = 0x47,
        op_fnmsub = 0x4B,
        op_fnmadd = 0x4F,
        op_floating_operation = 0x53,
        op_memory_order = 0xF,
        op_system = 0x73,
    };

    enum ArithmeticFunction : uint8_t {
        arith_add = 0,
        arith_shift_left = 1,
        arith_signed_less = 2,
        arith_unsigned_less = 3,
        arith_xor = 4,
        arith_shift_right = 5,
        arith_or = 6,
        arith_and = 7,
    };

    enum RegisterFunction : uint8_t {
        reg_base = 0x00,
        reg_multiply_divide = 0x01,
        reg_pack = 0x04,
        reg_min_max = 0x05,
        reg_alternate = 0x20,
        reg_rotate = 0x30,
    };

    enum MemoryFunction : uint8_t {
        mem_byte = 0,
        mem_halfword = 1,
        mem_word = 2,
        mem_byte_unsigned = 4,
        mem_halfword_unsigned = 5,
    };

    enum BranchFunction : uint8_t {
        branch_equal = 0,
        branch_not_equal = 1,
        branch_less_signed = 4,
        branch_greater_equal_signed = 5,
        branch_less_unsigned = 6,
        branch_greater_equal_unsigned = 7,
    };

    enum UnaryEncoding : uint16_t {
        unary_clz = 0x600,
        unary_ctz = 0x601,
        unary_cpop = 0x602,
        unary_sext_b = 0x604,
        unary_sext_h = 0x605,
        unary_orc_b = 0x287,
        unary_rev8 = 0x698,
    };

    enum FloatingFunction : uint8_t {
        fp_add = 0x00,
        fp_subtract = 0x04,
        fp_multiply = 0x08,
        fp_divide = 0x0C,
        fp_sign_inject = 0x10,
        fp_min_max = 0x14,
        fp_sqrt = 0x2C,
        fp_compare = 0x50,
        fp_to_integer = 0x60,
        fp_from_integer = 0x68,
        fp_move_to_integer_or_classify = 0x70,
        fp_move_from_integer = 0x78,
    };

    static uint8_t rd_field(uint32_t bits) { return (bits >> rd_shift) & register_index_mask; }
    static uint8_t rs1_field(uint32_t bits) { return (bits >> rs1_shift) & register_index_mask; }
    static uint8_t rs2_field(uint32_t bits) { return (bits >> rs2_shift) & register_index_mask; }
    static uint8_t funct3_field(uint32_t bits) { return (bits >> funct3_shift) & funct3_mask; }
    static uint8_t funct7_field(uint32_t bits) { return (bits >> funct7_shift) & funct7_mask; }
    static int32_t immediate_i(uint32_t bits) { return static_cast<int32_t>(bits) >> rs2_shift; }
    static int32_t immediate_s(uint32_t bits) {
        return (static_cast<int32_t>(bits) >> funct7_shift) * (1 << store_immediate_low_bits) +
               rd_field(bits);
    }

    // R-Type: [funct7][rs2][rs1][funct3][rd][opcode]
    Instruction decode_R(uint32_t b) const {
        uint8_t rd = rd_field(b), rs1 = rs1_field(b), rs2 = rs2_field(b);
        uint8_t f3 = funct3_field(b), f7 = funct7_field(b);

        if (f7 == reg_base) {
            switch (f3) {
                case arith_add: return Instruction(ADD(rd, rs1, rs2));
                case arith_shift_left: return Instruction(SLL(rd, rs1, rs2));
                case arith_signed_less: return Instruction(SLT(rd, rs1, rs2));
                case arith_unsigned_less: return Instruction(SLTU(rd, rs1, rs2));
                case arith_xor: return Instruction(XOR(rd, rs1, rs2));
                case arith_shift_right: return Instruction(SRL(rd, rs1, rs2));
                case arith_or: return Instruction(OR(rd, rs1, rs2));
                case arith_and: return Instruction(AND(rd, rs1, rs2));
            }
        }
        using IT = InstructionType;
        const auto operation = [&](IT type) {
            return Instruction{.type = type, .rd = rd, .rs1 = rs1, .rs2 = rs2};
        };
        switch (f7) {
            case reg_multiply_divide: {
                constexpr IT types[] = {IT::MUL, IT::MULH, IT::MULHSU, IT::MULHU,
                                        IT::DIV, IT::DIVU, IT::REM, IT::REMU};
                return operation(types[f3]);
            }
            case reg_pack:
                if (f3 == zext_halfword_funct3 && rs2 == Reg::zero) return operation(IT::ZEXT_H);
                break;
            case reg_min_max: {
                constexpr IT types[] = {IT::MIN, IT::MINU, IT::MAX, IT::MAXU};
                if (f3 >= min_max_first_funct3) return operation(types[f3 - min_max_first_funct3]);
                break;
            }
            case reg_alternate:
                if (f3 == arith_add) return SUB(rd, rs1, rs2);
                if (f3 == arith_xor) return operation(IT::XNOR);
                if (f3 == arith_shift_right) return SRA(rd, rs1, rs2);
                if (f3 == arith_or) return operation(IT::ORN);
                if (f3 == arith_and) return operation(IT::ANDN);
                break;
            case reg_rotate:
                if (f3 == arith_shift_left) return operation(IT::ROL);
                if (f3 == arith_shift_right) return operation(IT::ROR);
                break;
        }
        throw IllegalInstruction32(b);
    }

    // I-Type: [imm][rs1][funct3][rd][opcode]
    Instruction decode_I_arithmetic(uint32_t b) const {
        uint8_t rd = rd_field(b), rs1 = rs1_field(b), f3 = funct3_field(b);
        int32_t imm = immediate_i(b);
        uint8_t shamt = rs2_field(b);
        uint8_t f7 = funct7_field(b);

        using IT = InstructionType;
        const auto unary = [&](IT type) { return Instruction{.type = type, .rd = rd, .rs1 = rs1}; };

        switch (f3) {
            case arith_add: return (rs1 == Reg::zero) ? Instruction(LI(rd, imm)) : Instruction(ADDI(rd, rs1, imm));
            case arith_signed_less: return Instruction(SLTI(rd, rs1, imm));
            case arith_unsigned_less: return Instruction(SLTIU(rd, rs1, imm));
            case arith_xor: return Instruction(XORI(rd, rs1, imm));
            case arith_or: return Instruction(ORI(rd, rs1, imm));
            case arith_and: return Instruction(ANDI(rd, rs1, imm));
            case arith_shift_left:
                if (f7 == reg_base) return SLLI(rd, rs1, shamt);
                switch (b >> rs2_shift) {
                    case unary_clz: return unary(IT::CLZ);
                    case unary_ctz: return unary(IT::CTZ);
                    case unary_cpop: return unary(IT::CPOP);
                    case unary_sext_b: return unary(IT::SEXT_B);
                    case unary_sext_h: return unary(IT::SEXT_H);
                }
                break;
            case arith_shift_right:
                if (f7 == reg_base) return SRLI(rd, rs1, shamt);
                if (f7 == reg_alternate) return SRAI(rd, rs1, shamt);
                if (f7 == reg_rotate) return Instruction{.type = IT::RORI, .rd = rd, .rs1 = rs1, .shamt = shamt};
                if ((b >> rs2_shift) == unary_orc_b) return unary(IT::ORC_B);
                if ((b >> rs2_shift) == unary_rev8) return unary(IT::REV8);
                break;
        }
        throw IllegalInstruction32(b);
    }

    Instruction decode_I_load(uint32_t b) const {
        uint8_t rd = rd_field(b), rs1 = rs1_field(b), f3 = funct3_field(b);
        int32_t imm = immediate_i(b);
        switch (f3) {
            case mem_byte: return Instruction(LB(rd, rs1, imm));
            case mem_halfword: return Instruction(LH(rd, rs1, imm));
            case mem_word: return Instruction(LW(rd, rs1, imm));
            case mem_byte_unsigned: return Instruction(LBU(rd, rs1, imm));
            case mem_halfword_unsigned: return Instruction(LHU(rd, rs1, imm));
        }
        throw IllegalInstruction32(b);
    }

    // S-Type: [imm11:5][rs2][rs1][funct3][imm4:0][opcode]
    Instruction decode_S(uint32_t b) const {
        uint8_t rs1 = rs1_field(b), rs2 = rs2_field(b), f3 = funct3_field(b);
        int32_t imm = immediate_s(b);
        switch (f3) {
            case mem_byte: return Instruction(SB(rs1, rs2, imm));
            case mem_halfword: return Instruction(SH(rs1, rs2, imm));
            case mem_word: return Instruction(SW(rs1, rs2, imm));
        }
        throw IllegalInstruction32(b);
    }

    // B-Type: [imm12][imm10:5][rs2][rs1][funct3][imm4:1][imm11][opcode]
    Instruction decode_B(uint32_t b) const {
        uint8_t rs1 = rs1_field(b), rs2 = rs2_field(b), f3 = funct3_field(b);
        constexpr unsigned immediate_sign = 12;
        constexpr unsigned bit11_destination = 11;
        constexpr unsigned bits10_to_5_mask = 0x3f;
        constexpr unsigned bits10_to_5_destination = 5;
        constexpr unsigned bits4_to_1_source = 8;
        constexpr unsigned bits4_to_1_mask = 0xf;
        constexpr unsigned bits4_to_1_destination = 1;
        const int32_t imm = ((static_cast<int32_t>(b) >> sign_bit) << immediate_sign) |
                            (((b >> rd_shift) & 1u) << bit11_destination) |
                            (((b >> funct7_shift) & bits10_to_5_mask) << bits10_to_5_destination) |
                            (((b >> bits4_to_1_source) & bits4_to_1_mask) << bits4_to_1_destination);
        switch (f3) {
            case branch_equal: return Instruction(BEQ(rs1, rs2, imm));
            case branch_not_equal: return Instruction(BNE(rs1, rs2, imm));
            case branch_less_signed: return Instruction(BLT(rs1, rs2, imm));
            case branch_greater_equal_signed: return Instruction(BGE(rs1, rs2, imm));
            case branch_less_unsigned: return Instruction(BLTU(rs1, rs2, imm));
            case branch_greater_equal_unsigned: return Instruction(BGEU(rs1, rs2, imm));
        }
        throw IllegalInstruction32(b);
    }

    Instruction decode_U(uint32_t b, bool is_lui) const {
        uint8_t rd = rd_field(b);
        int32_t imm = static_cast<int32_t>(b & upper_immediate_mask);
        return is_lui ? Instruction(LUI(rd, imm)) : Instruction(AUIPC(rd, imm));
    }

    Instruction decode_J(uint32_t b) const {
        uint8_t rd = rd_field(b);
        constexpr unsigned immediate_sign = 20;
        constexpr unsigned bits19_to_12_offset = 12;
        constexpr unsigned bit11_source = 20;
        constexpr unsigned bit11_destination = 11;
        constexpr unsigned bits10_to_1_source = 21;
        constexpr unsigned bits10_to_1_mask = 0x3ff;
        constexpr unsigned bits10_to_1_destination = 1;
        const int32_t imm = ((static_cast<int32_t>(b) >> sign_bit) << immediate_sign) |
                            (((b >> bits19_to_12_offset) & byte_mask) << bits19_to_12_offset) |
                            (((b >> bit11_source) & 1u) << bit11_destination) |
                            (((b >> bits10_to_1_source) & bits10_to_1_mask) << bits10_to_1_destination);
        return Instruction(JAL(rd, imm));
    }

    Instruction decode_I_jalr(uint32_t b) const {
        uint8_t rd = rd_field(b), rs1 = rs1_field(b);
        int32_t imm = immediate_i(b);
        return Instruction(JALR(rd, rs1, imm));
    }

    static Instruction decode_fp_memory(uint32_t bits, uint8_t opcode) {
        using IT = InstructionType;
        if (funct3_field(bits) != mem_word) throw IllegalInstruction32(bits);
        const auto rd = rd_field(bits);
        const auto rs1 = rs1_field(bits);
        if (opcode == op_floating_load) {
            return Instruction{.type = IT::FLW, .rd = rd, .rs1 = rs1,
                               .imm = immediate_i(bits)};
        }
        const auto rs2 = rs2_field(bits);
        const auto imm = immediate_s(bits);
        return Instruction{.type = IT::FSW, .rs1 = rs1, .rs2 = rs2, .imm = imm};
    }

    static uint8_t decode_rounding_mode(uint32_t bits) {
        const uint8_t rm = funct3_field(bits);
        if (rm > fp_max_static_rounding && rm != fp_dynamic_rounding) throw IllegalInstruction32(bits);
        return rm;
    }

    static Instruction decode_fused(uint32_t bits, uint8_t opcode) {
        using IT = InstructionType;
        if (((bits >> funct7_shift) & fp_format_mask) != fp_format_single) throw IllegalInstruction32(bits);
        constexpr IT types[] = {IT::FMADD_S, IT::FMSUB_S, IT::FNMSUB_S, IT::FNMADD_S};
        return Instruction{.type = types[(opcode - op_fmadd) / (op_fmsub - op_fmadd)],
                           .rd = rd_field(bits),
                           .rs1 = rs1_field(bits),
                           .rs2 = rs2_field(bits),
                           .rs3 = static_cast<uint8_t>(bits >> rs3_shift), .rm = decode_rounding_mode(bits)};
    }

    static Instruction decode_fp(uint32_t bits) {
        using IT = InstructionType;
        const auto rd = rd_field(bits);
        const auto rs1 = rs1_field(bits);
        const auto rs2 = rs2_field(bits);
        const uint8_t funct3 = funct3_field(bits);

        const auto rounded = [&](IT type, uint8_t source2 = 0) {
            return Instruction{.type = type, .rd = rd, .rs1 = rs1, .rs2 = source2,
                               .rm = decode_rounding_mode(bits)};
        };
        const auto operation = [&](IT type) {
            return Instruction{.type = type, .rd = rd, .rs1 = rs1, .rs2 = rs2};
        };

        switch (funct7_field(bits)) {
            case fp_add: return rounded(IT::FADD_S, rs2);
            case fp_subtract: return rounded(IT::FSUB_S, rs2);
            case fp_multiply: return rounded(IT::FMUL_S, rs2);
            case fp_divide: return rounded(IT::FDIV_S, rs2);
            case fp_sign_inject: {
                constexpr IT types[] = {IT::FSGNJ_S, IT::FSGNJN_S, IT::FSGNJX_S};
                if (funct3 < std::size(types)) return operation(types[funct3]);
                break;
            }
            case fp_min_max:
                if (funct3 == fp_minimum) return operation(IT::FMIN_S);
                if (funct3 == fp_maximum) return operation(IT::FMAX_S);
                break;
            case fp_sqrt:
                if (rs2 == Reg::zero) return rounded(IT::FSQRT_S);
                break;
            case fp_compare: {
                constexpr IT types[] = {IT::FLE_S, IT::FLT_S, IT::FEQ_S};
                if (funct3 < std::size(types)) return operation(types[funct3]);
                break;
            }
            case fp_to_integer:
                if (rs2 <= fp_integer_unsigned) return rounded(rs2 == fp_integer_signed ? IT::FCVT_W_S : IT::FCVT_WU_S);
                break;
            case fp_from_integer:
                if (rs2 <= fp_integer_unsigned) return rounded(rs2 == fp_integer_signed ? IT::FCVT_S_W : IT::FCVT_S_WU);
                break;
            case fp_move_to_integer_or_classify:
                if (rs2 == Reg::zero) {
                    if (funct3 == fp_move) return operation(IT::FMV_X_W);
                    if (funct3 == fp_classify) return operation(IT::FCLASS_S);
                }
                break;
            case fp_move_from_integer:
                if (rs2 == Reg::zero && funct3 == fp_move) return operation(IT::FMV_W_X);
                break;
        }
        throw IllegalInstruction32(bits);
    }

    Instruction decode_System(uint32_t b) const {
        uint32_t funct12 = (b >> rs2_shift) & system_immediate_mask;
        uint32_t funct3  = funct3_field(b);
        if (funct3 == system_environment) {
            if (funct12 == system_ecall) return Instruction(ECALL());
            if (funct12 == system_ebreak) return Instruction(EBREAK());
        }
        if ((funct3 & csr_operation_mask) != 0) {
            using IT = InstructionType;
            constexpr IT registers[] = {IT::CSRRW, IT::CSRRS, IT::CSRRC};
            constexpr IT immediates[] = {IT::CSRRWI, IT::CSRRSI, IT::CSRRCI};
            const bool immediate = (funct3 & csr_immediate_bit) != 0;
            const auto type = (immediate ? immediates : registers)[(funct3 & csr_operation_mask) - csr_write_operation];
            const auto source = rs1_field(b);
            return Instruction{.type = type, .rd = rd_field(b),
                               .rs1 = immediate ? uint8_t{0} : source, .imm = immediate ? source : 0,
                               .csr = static_cast<uint16_t>(funct12)};
        }

        throw IllegalInstruction32(b);
    }
    Instruction decode_MiscMem(uint32_t b) const {
        uint32_t funct3 = funct3_field(b);

        switch (funct3) {
            case fence_data: return Instruction(FENCE());
            case fence_instruction: return Instruction(FENCE_I());
            default: throw IllegalInstruction32(b);
        }
    }

};

} // namespace rv

