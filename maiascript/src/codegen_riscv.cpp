#include "codegen_riscv.hpp"
#include <sstream>
#include <unordered_map>
#include <algorithm>
#include <cstring>
#include <string_view>
#include <utility>

namespace maiascript {

static std::string getQualifiedNameFromMember(const std::shared_ptr<MemberExpr>& mem) {
    if (!mem) return "";
    std::string base;
    if (auto v = ast_cast<VarExpr>(mem->target)) {
        base = v->name;
    } else if (auto m = ast_cast<MemberExpr>(mem->target)) {
        base = getQualifiedNameFromMember(m);
    }
    if (base.empty()) return "";
    return base + "_" + mem->member;
}

CodegenRISCV::CodegenRISCV(const CodegenOptions& opts)
    : options(opts), labelCounter(0), currentFrameSize(0) {}

std::string CodegenRISCV::newLabel(const std::string& prefix) {
    std::stringstream ss;
    ss << ".L" << prefix << "_" << (++labelCounter);
    return ss.str();
}

std::string CodegenRISCV::resolveClassName(const std::string& name) const {
    std::string s = name;
    for (char& c : s) {
        if (c == '.') c = '_';
    }
    if (classes.find(s) != classes.end() || structs.find(s) != structs.end()) {
        return s;
    }
    for (const auto& ns : namespaces) {
        std::string cand = ns + "_" + s;
        if (classes.find(cand) != classes.end() || structs.find(cand) != structs.end()) {
            return cand;
        }
    }
    return s;
}

static bool resultValue(const Type& type) {
    return type.kind == TypeKind::Result && !type.isPointer() && !type.isArray();
}

int CodegenRISCV::getTypeSize(const Type& t) {
    if (t.isPointer()) return 4;
    if (t.kind == TypeKind::Custom) {
        std::string sname = resolveClassName(t.name);
        auto it = structs.find(sname);
        if (it != structs.end()) {
            int s = it->second.totalSize;
            if (t.isArray()) s *= t.arraySize;
            return s;
        }
        return t.isArray() ? 4 * t.arraySize : 4;
    }
    if (t.kind == TypeKind::String) return 4;
    if (t.kind == TypeKind::Option) return 4;
    uint32_t sz = t.size();
    return sz > 0 ? (int)sz : 4;
}

int CodegenRISCV::getElemSize(const Type& t) {
    if (t.kind == TypeKind::String) return 1;
    if (t.kind == TypeKind::Char || t.kind == TypeKind::I8 || t.kind == TypeKind::U8) return 1;
    if (t.kind == TypeKind::I16 || t.kind == TypeKind::U16) return 2;
    if (t.kind == TypeKind::I64 || t.kind == TypeKind::U64 || t.kind == TypeKind::F64) return 8;
    return 4;
}

std::string CodegenRISCV::getOrCreateString(const std::string& str) {
    auto it = stringLabels.find(str);
    if (it != stringLabels.end()) {
        return it->second;
    }
    std::stringstream ss;
    ss << ".Lstr_" << stringLiterals.size();
    std::string lbl = ss.str();
    stringLiterals.push_back(str);
    stringLabels[str] = lbl;
    return lbl;
}

bool CodegenRISCV::isFloatExpr(const std::shared_ptr<Expr>& expr) {
    if (!expr) return false;
    if (auto lit = ast_cast<LiteralExpr>(expr)) {
        return lit->litKind == LiteralKind::Float;
    }
    if (auto v = ast_cast<VarExpr>(expr)) {
        auto it = currentVarTypes.find(v->name);
        if (it != currentVarTypes.end()) {
            return it->second.isFloat();
        }
        if (!currentClass.empty()) {
            auto sit = structs.find(currentClass);
            if (sit != structs.end()) {
                auto fit = sit->second.fields.find(v->name);
                if (fit != sit->second.fields.end()) {
                    return fit->second.type.isFloat();
                }
            }
        }
        std::string gName = v->name;
        if (!globalVars.count(gName) && !currentFunc.empty()) {
            size_t us = currentFunc.rfind('_');
            if (us != std::string::npos && globalVars.count(currentFunc.substr(0, us + 1) + v->name)) {
                gName = currentFunc.substr(0, us + 1) + v->name;
            } else {
                size_t fs = currentFunc.find('_');
                if (fs != std::string::npos && globalVars.count(currentFunc.substr(0, fs + 1) + v->name)) {
                    gName = currentFunc.substr(0, fs + 1) + v->name;
                }
            }
        }
        if (globalVars.count(gName)) {
            return globalVars[gName]->type.isFloat();
        }
    }
    if (auto mem = ast_cast<MemberExpr>(expr)) {
        std::string qname = getQualifiedNameFromMember(mem);
        if (!qname.empty() && globalVars.count(qname)) {
            return globalVars[qname]->type.isFloat();
        }
        if (auto targetVar = ast_cast<VarExpr>(mem->target)) {
            std::string tName;
            if (targetVar->name == "this") {
                tName = currentClass;
            } else {
                auto vtIt = currentVarTypes.find(targetVar->name);
                if (vtIt != currentVarTypes.end()) {
                    tName = vtIt->second.name;
                } else if (!currentClass.empty() && structs.count(currentClass) && structs[currentClass].fields.count(targetVar->name)) {
                    tName = structs[currentClass].fields[targetVar->name].type.name;
                } else if (globalVars.count(targetVar->name)) {
                    tName = globalVars[targetVar->name]->type.name;
                }
            }
            if (!tName.empty()) {
                auto sit = structs.find(resolveClassName(tName));
                if (sit != structs.end()) {
                    auto fit = sit->second.fields.find(mem->member);
                    if (fit != sit->second.fields.end()) {
                        return fit->second.type.isFloat();
                    }
                }
            }
        }
    }
    if (auto choice = ast_cast<ConditionalExpr>(expr)) {
        return isFloatExpr(choice->yes) || isFloatExpr(choice->no);
    }
    if (auto bin = ast_cast<BinaryExpr>(expr)) {
        if (bin->op == "<" || bin->op == ">" || bin->op == "<=" || bin->op == ">=" || bin->op == "==" || bin->op == "!=" || bin->op == "&&" || bin->op == "||") {
            return false;
        }
        return isFloatExpr(bin->left) || isFloatExpr(bin->right);
    }
    if (auto u = ast_cast<UnaryExpr>(expr)) {
        if (u->op == "-") return isFloatExpr(u->operand);
    }
    if (auto call = ast_cast<CallExpr>(expr)) {
        auto fit = functionReturnTypes.find(selectOverload(call->callee, call->args));
        if (fit != functionReturnTypes.end()) {
            return fit->second.isFloat();
        }
        if (!currentFunc.empty()) {
            size_t us = currentFunc.rfind('_');
            if (us != std::string::npos) {
                std::string cand = currentFunc.substr(0, us + 1) + call->callee;
                auto cit = functionReturnTypes.find(cand);
                if (cit != functionReturnTypes.end()) return cit->second.isFloat();
            }
            size_t fs = currentFunc.find('_');
            if (fs != std::string::npos) {
                std::string cand = currentFunc.substr(0, fs + 1) + call->callee;
                auto cit = functionReturnTypes.find(cand);
                if (cit != functionReturnTypes.end()) return cit->second.isFloat();
            }
        }
    }
    if (auto mcall = ast_cast<MethodCallExpr>(expr)) {
        if (mcall->method == "value") {
            if (auto targetVar = ast_cast<VarExpr>(mcall->object)) {
                auto vtIt = currentVarTypes.find(targetVar->name);
                if (vtIt != currentVarTypes.end()) {
                    if (vtIt->second.name.find("<f32") != std::string::npos ||
                        vtIt->second.name.find("<f64") != std::string::npos) {
                        return true;
                    }
                }
            }
        }
        if (auto targetVar = ast_cast<VarExpr>(mcall->object)) {
            if (namespaces.count(targetVar->name)) {
                auto fit = functionReturnTypes.find(selectOverload(targetVar->name + "_" + mcall->method, mcall->args));
                if (fit != functionReturnTypes.end()) {
                    return fit->second.isFloat();
                }
            }
        }
        std::string cName;
        if (auto targetVar = ast_cast<VarExpr>(mcall->object)) {
            if (targetVar->name == "this") {
                cName = currentClass;
            } else {
                auto vtIt = currentVarTypes.find(targetVar->name);
                if (vtIt != currentVarTypes.end()) cName = vtIt->second.name;
            }
        }
        if (!cName.empty()) {
            auto fit = functionReturnTypes.find(cName + "_" + mcall->method);
            if (fit != functionReturnTypes.end()) {
                return fit->second.isFloat();
            }
        }
    }
    return false;
}

// Resolve overloads by arity and known argument types. Unknown arguments
// cannot break ties. Reject ambiguity instead of silently using the last label.
std::string CodegenRISCV::selectOverload(const std::string& name,
                                        const std::vector<std::shared_ptr<Expr>>& args) {
    auto found = overloads.find(name);
    if (found == overloads.end() || found->second.size() == 1) return name;
    std::string match;
    for (const auto& candidate : found->second) {
        if (candidate.params.size() != args.size()) continue;
        bool compatible = true;
        for (size_t i = 0; i < args.size(); ++i) {
            Type actual;
            const auto& param = candidate.params[i].type;
            auto unary = ast_cast<UnaryExpr>(args[i]);
            bool address = unary && unary->op == "&";
            if (auto v = ast_cast<VarExpr>(address ? unary->operand : args[i])) {
                if (currentVarTypes.count(v->name)) actual = currentVarTypes.at(v->name);
                else if (globalVars.count(v->name)) actual = globalVars.at(v->name)->type;
                else continue;
                if (address) ++actual.pointerLevel;
            } else if (auto obj = ast_cast<NewExpr>(args[i])) {
                actual = Type(TypeKind::Custom, obj->className, 1);
            } else if (auto literal = ast_cast<LiteralExpr>(args[i])) {
                if (literal->litKind == LiteralKind::String) actual.kind = TypeKind::String;
                else if (literal->litKind == LiteralKind::Float) actual.kind = TypeKind::F32;
                else if (literal->litKind != LiteralKind::Int) continue;
            } else if (auto call = ast_cast<MethodCallExpr>(args[i])) {
                auto ns = ast_cast<VarExpr>(call->object);
                if (!ns || !namespaces.count(ns->name)) continue;
                auto fn = functionReturnTypes.find(ns->name + "_" + call->method);
                if (fn == functionReturnTypes.end()) continue;
                actual = fn->second;
            } else continue;
            if (param.kind != actual.kind || param.pointerLevel != actual.pointerLevel ||
                (param.kind == TypeKind::Custom && resolveClassName(param.name) != resolveClassName(actual.name))) {
                compatible = false;
                break;
            }
        }
        if (!compatible) continue;
        if (!match.empty()) fail("ambiguous overload for " + name);
        match = candidate.symbol;
    }
    if (match.empty()) fail("no matching overload for " + name);
    return match.empty() ? name : match;
}

void CodegenRISCV::scanLocals(const std::shared_ptr<Stmt>& stmt, std::vector<std::pair<std::string, Type>>& locals) {
    if (!stmt) return;
    if (auto v = ast_cast<VarDeclStmt>(stmt)) {
        bool found = false;
        for (const auto& l : locals) {
            if (l.first == v->name) { found = true; break; }
        }
        if (!found) {
            locals.emplace_back(v->name, v->type);
        }
    } else if (auto b = ast_cast<BlockStmt>(stmt)) {
        for (const auto& s : b->statements) {
            scanLocals(s, locals);
        }
    } else if (auto ifs = ast_cast<IfStmt>(stmt)) {
        scanLocals(ifs->thenBranch, locals);
        scanLocals(ifs->elseBranch, locals);
    } else if (auto wh = ast_cast<WhileStmt>(stmt)) {
        scanLocals(wh->body, locals);
    } else if (auto sw = ast_cast<SwitchStmt>(stmt)) {
        for (const auto& arm : sw->arms) scanLocals(arm.body, locals);
    } else if (auto each = ast_cast<ForeachStmt>(stmt)) {
        // Private slots let nested loops reuse the source-level element name.
        auto key = newLabel("iterator");
        iterators[each.get()] = key;
        locals.emplace_back(key, Type(TypeKind::I32));
        locals.emplace_back(key + "_item", each->type);
        scanLocals(each->body, locals);
    } else if (auto fr = ast_cast<ForStmt>(stmt)) {
        scanLocals(fr->init, locals);
        scanLocals(fr->body, locals);
    } else if (auto df = ast_cast<DeferStmt>(stmt)) {
        if (std::none_of(locals.begin(), locals.end(), [](const auto& l) { return l.first == ".return"; }))
            locals.emplace_back(".return", Type(TypeKind::I32));
        scanLocals(df->stmt, locals);
    }
}

std::string CodegenRISCV::generateAssembly(const std::shared_ptr<Program>& program) {
    std::stringstream out;
    out << ".text\n";
    out << ".align 2\n\n";

    diagnostic.clear();
    needsDoublePromotion = false;
    if (!program) {
        fail("missing program");
        return {};
    }

    stringLiterals.clear();
    stringLabels.clear();
    structs.clear();
    classes.clear();
    namespaces = program->namespaces;
    currentClass.clear();
    functionReturnTypes.clear();
    globalVars.clear();
    for (const auto& g : program->getGlobals()) {
        if (g->type.kind == TypeKind::Result && (g->init || !resultValue(g->type)))
            fail("declare a scalar Result global and initialize it in a function");
        globalVars[g->name] = g;
    }

    // 1. Pre-scan struct definitions
    for (const auto& s : program->getStructs()) {
        StructInfo sinfo;
        sinfo.name = s->name;
        int offset = 0;
        for (const auto& f : s->fields) {
            if (f.type.kind == TypeKind::Result) fail("Result fields are unsupported");
            int fsize = f.type.size();
            if (fsize == 0) fsize = 4;
            int align = (fsize >= 4) ? 4 : (fsize == 2 ? 2 : 1);
            offset = (offset + align - 1) & ~(align - 1);
            sinfo.fields[f.name] = {f.name, f.type, offset};
            offset += fsize;
        }
        sinfo.totalSize = (offset + 3) & ~3;
        structs[s->name] = sinfo;
    }

    // 1b. Pre-scan class definitions
    for (const auto& c : program->getClasses()) {
        classes[c->name] = c;
        StructInfo sinfo;
        sinfo.name = c->name;
        int offset = 0;
        for (const auto& f : c->fields) {
            if (f.type.kind == TypeKind::Result) fail("Result fields are unsupported");
            int fsize = f.type.size();
            if (fsize == 0) fsize = 4;
            int align = (fsize >= 4) ? 4 : (fsize == 2 ? 2 : 1);
            offset = (offset + align - 1) & ~(align - 1);
            sinfo.fields[f.name] = {f.name, f.type, offset};
            offset += fsize;
        }
        sinfo.totalSize = (offset + 3) & ~3;
        if (sinfo.totalSize == 0) sinfo.totalSize = 4;
        structs[c->name] = sinfo;

        bool hasCtor = false;
        for (const auto& m : c->methods) {
            std::string mName = m->isConstructor ? c->name : m->name;
            if (m->isConstructor) hasCtor = true;
            functionReturnTypes[c->name + "_" + mName] = m->returnType;
        }
        if (!hasCtor) {
            functionReturnTypes[c->name + "_" + c->name] = Type(TypeKind::Void);
        }
    }

    // Keep the public spelling for the first definition. Additional
    // overloads require distinct assembly labels, including their epilogues.
    overloads.clear();
    auto functions = program->getFunctions();
    for (auto& fn : functions) {
        if (!fn->isExtern) {
            auto& variants = overloads[fn->name];
            if (!variants.empty()) {
                fn = std::make_shared<FunctionDecl>(*fn);
                fn->name += "__overload" + std::to_string(variants.size());
            }
            variants.push_back({fn->name, fn->params});
        }
        functionReturnTypes[fn->name] = fn->returnType;
    }
    for (const auto& fn : functions) emitFunction(fn, out);

    // 3b. Emit class methods
    for (const auto& c : program->getClasses()) {
        bool hasCtor = false;
        for (const auto& m : c->methods) {
            if (m->isConstructor) hasCtor = true;
            emitMethod(c, m, out);
        }
        if (!hasCtor) {
            std::string ctorName = c->name + "_" + c->name;
            out << ".globl " << ctorName << "\n";
            out << ctorName << ":\n";
            const auto& sinfo = structs[c->name];
            for (const auto& f : c->fields) {
                int fOffset = sinfo.fields.at(f.name).offset;
                if (f.defaultInit) {
                    if (auto lit = ast_cast<LiteralExpr>(f.defaultInit)) {
                        if (lit->litKind == LiteralKind::Int) {
                            out << "    li t0, " << lit->intVal << "\n";
                            out << "    sw t0, " << fOffset << "(a0)\n";
                        } else if (lit->litKind == LiteralKind::Float) {
                            float fl = (float)lit->floatVal;
                            uint32_t bits = 0;
                            std::memcpy(&bits, &fl, 4);
                            out << "    li t0, " << (int32_t)bits << "\n";
                            out << "    sw t0, " << fOffset << "(a0)\n";
                        } else {
                            out << "    sw zero, " << fOffset << "(a0)\n";
                        }
                    } else {
                        out << "    sw zero, " << fOffset << "(a0)\n";
                    }
                } else {
                    out << "    sw zero, " << fOffset << "(a0)\n";
                }
            }
            out << "    ret\n\n";
        }
    }

    // RV32F lacks fcvt.d.s. Widen the exact binary32 bits in t0 to t0:t1
    // without a new runtime import. Preserve a0..a7 across this local call.
    // t2 holds the left-aligned fraction, t3 the rebased exponent.
    if (needsDoublePromotion) out << R"(
.Lpromote:
	srli t1, t0, 31
	slli t1, t1, 31
	slli t2, t0, 9
	slli t3, t0, 1
	srli t3, t3, 24
	beq t3, zero, .Ltiny
	li t4, 255
	beq t3, t4, .Lspecial
	addi t3, t3, 896
	jal zero, .Lpack
.Lspecial:
	li t3, 2047
	jal zero, .Lpack
.Ltiny:
	beq t2, zero, .Lpack
	li t3, 896
.Lnormalize:
	blt t2, zero, .Lleading
	slli t2, t2, 1
	addi t3, t3, -1
	jal zero, .Lnormalize
.Lleading:
	slli t2, t2, 1
.Lpack:
	slli t0, t2, 20
	srli t2, t2, 12
	slli t3, t3, 20
	or t1, t1, t3
	or t1, t1, t2
	ret
)";

    // 4. Emit global variables in .data
    if (!globalVars.empty()) {
        out << ".data\n";
        out << ".align 2\n";
        for (const auto& pair : globalVars) {
            const auto& g = pair.second;
            out << ".globl " << g->name << "\n";
            out << g->name << ":\n";
            if (resultValue(g->type)) {
                out << "    .word 0\n    .word 0\n    .word 0\n";
            } else if (g->init) {
                if (auto lit = ast_cast<LiteralExpr>(g->init)) {
                    if (lit->litKind == LiteralKind::Int) {
                        out << "    .word " << lit->intVal << "\n";
                    } else if (lit->litKind == LiteralKind::String) {
                        std::string lbl = getOrCreateString(lit->strVal);
                        out << "    .word " << lbl << "\n";
                    } else if (lit->litKind == LiteralKind::Float) {
                        float fl = (float)lit->floatVal;
                        uint32_t bits = 0;
                        std::memcpy(&bits, &fl, 4);
                        out << "    .word " << (int32_t)bits << "\n";
                    } else {
                        out << "    .word 0\n";
                    }
                } else {
                    out << "    .word 0\n";
                }
            } else {
                out << "    .word 0\n";
            }
        }
        out << "\n";
    }

    // 5. Emit string literals in .rodata
    if (!stringLiterals.empty()) {
        out << ".section .rodata\n";
        out << ".align 2\n";
        for (const auto& s : stringLiterals) {
            std::string lbl = stringLabels[s];
            out << lbl << ":\n";
            if (!s.empty() && s.front() == '"' && s.back() == '"') {
                out << "    .string " << s << "\n";
            } else {
                out << "    .string \"" << s << "\"\n";
            }
        }
        out << "\n";
    }

    if (!diagnostic.empty()) return {};
    std::string rawAssembly = out.str();
    out.str(std::string());
    out.clear();
    std::string assembly = optimizeAssembly(std::move(rawAssembly));
    return assembly;
}

std::string CodegenRISCV::optimizeAssembly(std::string input) {
    auto trim = [](std::string_view text) -> std::string_view {
        const size_t first = text.find_first_not_of(" \t\r\n");
        if (first == std::string_view::npos) return {};
        const size_t last = text.find_last_not_of(" \t\r\n");
        return text.substr(first, last - first + 1U);
    };

    bool changed = true;
    int passes = 0;
    while (changed && passes < 10) {
        changed = false;
        passes++;
        std::string next;
        next.reserve(input.size());
        size_t offset = 0U;
        while (offset < input.size()) {
            const size_t lineEnd = input.find('\n', offset);
            const size_t currentEnd = lineEnd == std::string::npos
                ? input.size() : lineEnd;
            const std::string_view current(input.data() + offset,
                                           currentEnd - offset);
            const size_t nextStart = lineEnd == std::string::npos
                ? input.size() : lineEnd + 1U;
            const size_t nextEnd = nextStart < input.size()
                ? input.find('\n', nextStart) : std::string::npos;
            const bool hasNext = nextStart < input.size();
            const std::string_view following = hasNext
                ? std::string_view(input.data() + nextStart,
                    (nextEnd == std::string::npos ? input.size() : nextEnd) - nextStart)
                : std::string_view();
            const std::string_view currentTrimmed = trim(current);
            const std::string_view followingTrimmed = trim(following);
            size_t nextOffset = nextStart;

            // 1. Remove NOP: addi r, r, 0 or mv r, r
            if (currentTrimmed.rfind("addi ", 0) == 0) {
                const std::string_view rest = currentTrimmed.substr(5);
                const size_t c1 = rest.find(',');
                const size_t c2 = rest.rfind(',');
                if (c1 != std::string_view::npos &&
                    c2 != std::string_view::npos && c1 < c2) {
                    const std::string_view r1 = trim(rest.substr(0, c1));
                    const std::string_view r2 = trim(rest.substr(c1 + 1, c2 - c1 - 1));
                    const std::string_view imm = trim(rest.substr(c2 + 1));
                    if (r1 == r2 && imm == "0") {
                        changed = true;
                        offset = nextStart;
                        continue;
                    }
                }
            }
            if (currentTrimmed.rfind("mv ", 0) == 0) {
                const std::string_view rest = currentTrimmed.substr(3);
                const size_t c = rest.find(',');
                if (c != std::string_view::npos) {
                    const std::string_view r1 = trim(rest.substr(0, c));
                    const std::string_view r2 = trim(rest.substr(c + 1));
                    if (r1 == r2) {
                        changed = true;
                        offset = nextStart;
                        continue;
                    }
                }
            }

            // 2. Lookahead optimizations
            if (hasNext) {
                // 2a. sw r, off(sp) followed immediately by lw r, off(sp)
                if (currentTrimmed.rfind("sw ", 0) == 0 &&
                    followingTrimmed.rfind("lw ", 0) == 0) {
                    const std::string_view sw_rest = currentTrimmed.substr(3);
                    const std::string_view lw_rest = followingTrimmed.substr(3);
                    if (sw_rest == lw_rest) {
                        next.append(current.data(), current.size());
                        next.push_back('\n');
                        nextOffset = nextEnd == std::string::npos
                            ? input.size() : nextEnd + 1U;
                        changed = true;
                        offset = nextOffset;
                        continue;
                    }
                }

                // 2b. Jump to immediate next label: j .L or jal zero, .L followed by .L:
                if (currentTrimmed.rfind("jal zero, ", 0) == 0 ||
                    currentTrimmed.rfind("j ", 0) == 0) {
                    const std::string_view target = trim(
                        currentTrimmed.rfind("jal zero, ", 0) == 0
                            ? currentTrimmed.substr(10)
                            : currentTrimmed.substr(2));
                    const bool nextIsTargetLabel =
                        followingTrimmed.size() == target.size() + 1U &&
                        followingTrimmed.substr(0, target.size()) == target &&
                        followingTrimmed.back() == ':';
                    if (nextIsTargetLabel) {
                        changed = true;
                        offset = nextStart;
                        continue; // drop jump to next line
                    }
                }
            }

            next.append(current.data(), current.size());
            next.push_back('\n');
            offset = nextStart;
        }
        input.swap(next);
    }
    return input;
}

std::string CodegenRISCV::callTarget(const std::shared_ptr<CallExpr>& call, bool& isMethodOnThis) {
    std::string targetCallee = call->callee;
    isMethodOnThis = false;
    if (!currentClass.empty() && functionReturnTypes.count(currentClass + "_" + call->callee)) {
        targetCallee = currentClass + "_" + call->callee;
        isMethodOnThis = true;
    } else if (!currentFunc.empty()) {
        size_t us = currentFunc.rfind('_');
        if (us != std::string::npos && functionReturnTypes.count(currentFunc.substr(0, us + 1) + call->callee)) {
            targetCallee = currentFunc.substr(0, us + 1) + call->callee;
        } else {
            size_t fs = currentFunc.find('_');
            if (fs != std::string::npos && functionReturnTypes.count(currentFunc.substr(0, fs + 1) + call->callee)) {
                targetCallee = currentFunc.substr(0, fs + 1) + call->callee;
            }
        }
    }
    return selectOverload(targetCallee, call->args);
}

bool CodegenRISCV::isResultExpr(const std::shared_ptr<Expr>& expr) {
    std::string symbol;
    if (auto v = ast_cast<VarExpr>(expr)) {
        auto local = currentVarTypes.find(v->name);
        if (local != currentVarTypes.end()) return resultValue(local->second);
        auto global = globalVars.find(v->name);
        return global != globalVars.end() && resultValue(global->second->type);
    }
    if (auto call = ast_cast<CallExpr>(expr)) {
        if (call->callee == "Ok" || call->callee == "Err") return true;
        bool method;
        symbol = callTarget(call,method);
    } else if (auto m = ast_cast<MethodCallExpr>(expr)) {
        auto obj = ast_cast<VarExpr>(m->object);
        if (!obj) return false;
        std::string owner = obj->name;
        if (owner == "this") owner = currentClass;
        else if (currentVarTypes.count(owner)) owner = resolveClassName(currentVarTypes.at(owner).name);
        else if (globalVars.count(owner)) owner = resolveClassName(globalVars.at(owner)->type.name);
        symbol = selectOverload(owner+"_"+m->method,m->args);
    } else if (auto c = ast_cast<ConditionalExpr>(expr)) {
        return isResultExpr(c->yes) && isResultExpr(c->no);
    } else if (auto a = ast_cast<AssignExpr>(expr)) {
        return isResultExpr(a->target);
    }
    auto fn = functionReturnTypes.find(symbol);
    return fn != functionReturnTypes.end() && resultValue(fn->second);
}

// A Result is three RV32 words: tag, success payload, error payload.
// Internal calls return these in a0..a2. Arguments use an address valid
// through the call and are copied into the callee's own frame on entry.
static void copyResult(std::stringstream& out, const std::string& source,
                       int offset, const char* base = "sp") {
    for (int word : {0,4,8}) {
        out << "    lw t3, " << word << "(" << source << ")\n";
        out << "    sw t3, " << offset + word << "(" << base << ")\n";
    }
}

int CodegenRISCV::resultSlot(int depth) {
    // Slot -1 pins a return value across deferred statements. Sibling
    // arguments use distinct depths, and loop iterations reuse their slots.
    int slot = resultBase + 12 * (depth + 1);
    resultEnd = std::max(resultEnd, slot + 12);
    return slot;
}

void CodegenRISCV::emitResultCall(int depth, std::stringstream& out) {
    int slot = resultSlot(depth);
    for (int i = 0; i < 3; ++i)
        out << "    sw a" << i << ", " << slot + i*4 << "(sp)\n";
    out << "    addi a0, sp, " << slot << "\n";
}

void CodegenRISCV::emitResultReturn(std::stringstream& out,
                                    std::unordered_map<std::string, int>& offsets) {
    if (!currentDefers.empty()) {
        int slot = resultSlot(-1);
        copyResult(out, "a0", slot);
        emitCleanup(0, out, offsets);
        out << "    addi a0, sp, " << slot << "\n";
    }
    out << "    lw a2, 8(a0)\n    lw a1, 4(a0)\n    lw a0, 0(a0)\n";
    out << "    jal zero, .Lret_" << currentFunc << "\n";
}

void CodegenRISCV::emitBody(const std::shared_ptr<BlockStmt>& block, int base,
                            std::stringstream& code, std::unordered_map<std::string,int>& offsets) {
    resultBase = resultEnd = base;
    if (block) for (const auto& stmt : block->statements) emitStmt(stmt, code, offsets);
    emitCleanup(0, code, offsets);
    // Size the frame after lowering so functions only reserve live temporary depths.
    currentFrameSize = (resultEnd + 4 + 15) & ~15;
    if (currentFrameSize > 2047) fail("RV32 frame too large in " + currentFunc);
}

void CodegenRISCV::emitFunction(const std::shared_ptr<FunctionDecl>& fn, std::stringstream& out) {
    if (fn->isExtern) {
        if (fn->returnType.kind == TypeKind::Result) return fail("external Result return has no native ABI");
        out << ".globl " << fn->name << "\n";
        return;
    }

    currentFunc = fn->name;
    currentFuncReturnType = fn->returnType;
    emitFrame(fn->params, fn->body, false, out);
}

void CodegenRISCV::emitMethod(const std::shared_ptr<ClassDecl>& c,
                              const std::shared_ptr<MethodDecl>& m,
                              std::stringstream& out) {
    currentClass = c->name;
    currentFunc = c->name + "_" + (m->isConstructor ? c->name : m->name);
    currentFuncReturnType = m->returnType;
    emitFrame(m->params, m->body, m->isConstructor, out);
    currentClass.clear();
}

void CodegenRISCV::emitFrame(const std::vector<ParamDecl>& params,
                             const std::shared_ptr<BlockStmt>& block,
                             bool constructor, std::stringstream& out) {
    if (currentFuncReturnType.kind == TypeKind::Result && !resultValue(currentFuncReturnType))
        return fail("invalid Result return type");
    currentVarTypes.clear();
    currentDefers.clear();
    jumps.clear();
    iterators.clear();
    arrayLengths.clear();

    out << ".globl " << currentFunc << "\n";
    if (currentFunc == "main") {
        out << ".globl maia_module_main\n";
    }
    out << currentFunc << ":\n";
    if (currentFunc == "main") {
        out << "maia_module_main:\n";
    }

    // 1. Collect params and locals
    std::vector<std::pair<std::string, Type>> locals;
    if (!currentClass.empty())
        locals.emplace_back("this", Type(TypeKind::Custom,currentClass,1,0));
    for (const auto& p : params) {
        Type parameter = p.type;
        if (parameter.isArray()) {
            arrayLengths[p.name] = parameter.arraySize;
            parameter.arraySize = 0;
            ++parameter.pointerLevel;
        }
        locals.emplace_back(p.name, parameter);
    }
    scanLocals(block, locals);

    int scratchWords = 16;
    int runningOffset = scratchWords * 4;
    std::unordered_map<std::string, int> varOffsets;

    for (const auto& loc : locals) {
        if (loc.second.kind == TypeKind::Result && !resultValue(loc.second))
            return fail("Result pointers and arrays are unsupported");
        int varSize = getTypeSize(loc.second);
        varSize = (varSize + 3) & ~3; // 4-byte align
        varOffsets[loc.first] = runningOffset;
        currentVarTypes[loc.first] = loc.second;
        runningOffset += varSize;
    }

    std::stringstream body;
    emitBody(block, runningOffset, body, varOffsets);
    int raOffset = currentFrameSize - 4;

    // Prologue
    out << "    addi sp, sp, -" << currentFrameSize << "\n";
    out << "    sw ra, " << raOffset << "(sp)\n";

    // Save incoming arguments to their stack slots
    int intArgIdx = 0;
    if (!currentClass.empty()) {
        out << "    sw a0, " << varOffsets.at("this") << "(sp)\n";
        ++intArgIdx;
    }
    int floatArgIdx = 0;
    for (size_t i = 0; i < params.size(); ++i) {
        int off = varOffsets[params[i].name];
        if (params[i].type.isFloat()) {
            if (floatArgIdx < 8) {
                out << "    fsw fa" << floatArgIdx++ << ", " << off << "(sp)\n";
            }
        } else {
            if (intArgIdx < 8) {
                if (resultValue(params[i].type))
                    copyResult(out, "a" + std::to_string(intArgIdx++), off);
                else
                    out << "    sw a" << intArgIdx++ << ", " << off << "(sp)\n";
            }
        }
    }

    if (body.tellp() > 0) out << body.rdbuf();

    // Default return 0 if reached end of function
    if (constructor) {
        out << "    lw a0, " << varOffsets.at("this") << "(sp)\n";
    } else if (currentFuncReturnType.isFloat()) {
        out << "    fmv.w.x fa0, zero\n";
    } else {
        out << "    addi a0, zero, 0\n";
    }

    if (resultValue(currentFuncReturnType)) out << "    li a1, 0\n    li a2, 0\n";

    // Epilogue
    out << ".Lret_" << currentFunc << ":\n";
    out << "    lw ra, " << raOffset << "(sp)\n";
    out << "    addi sp, sp, " << currentFrameSize << "\n";
    out << "    ret\n\n";
}

// Emit only cleanup owned by scopes crossed by this edge. Keep the
// compile-time stack intact for other paths through the same statement.
void CodegenRISCV::emitCleanup(size_t base, std::stringstream& out,
                              std::unordered_map<std::string, int>& varOffsets) {
    if (base == currentDefers.size()) return;
    auto saved = currentDefers;
    for (size_t i = saved.size(); i > base; --i) {
        currentDefers.resize(i - 1);
        emitStmt(saved[i - 1], out, varOffsets);
    }
    currentDefers = std::move(saved);
}

void CodegenRISCV::emitTruth(const std::shared_ptr<Expr>& expr, std::stringstream& out,
                            std::unordered_map<std::string, int>& varOffsets, int depth) {
    if (isFloatExpr(expr)) {
        emitExpr(expr, "ft0", out, varOffsets, depth);
        out << "    fmv.w.x ft1, zero\n    feq.s t0, ft0, ft1\n    xori t0, t0, 1\n";
    } else {
        emitExpr(expr, "t0", out, varOffsets, depth);
    }
}

void CodegenRISCV::emitStmt(const std::shared_ptr<Stmt>& stmt, std::stringstream& out,
                            std::unordered_map<std::string, int>& varOffsets) {
    if (!stmt) return;

    if (auto v = ast_cast<VarDeclStmt>(stmt)) {
        int off = varOffsets[v->name];
        std::string clsName = resolveClassName(v->type.name);
        if (resultValue(v->type)) {
            if (v->initExpr) {
                if (!isResultExpr(v->initExpr)) return fail("expected Result initializer");
                emitExpr(v->initExpr, "t0", out, varOffsets);
                copyResult(out, "t0", off);
            } else {
                for (int word : {0,4,8}) out << "    sw zero, " << off + word << "(sp)\n";
            }
        } else if (classes.find(clsName) != classes.end() && !v->type.isPointer()) {
            auto call = ast_cast<CallExpr>(v->initExpr);
            if (call && call->callee == v->type.name) {
                // Constructor call with args
                for (size_t i = 0; i < call->args.size() && i < 7; ++i) {
                    int argSlot = (i + 1) * 4;
                    if (isFloatExpr(call->args[i])) {
                        emitExpr(call->args[i], "ft0", out, varOffsets, i + 1);
                        out << "    fsw ft0, " << argSlot << "(sp)\n";
                    } else {
                        emitExpr(call->args[i], "t0", out, varOffsets, i + 1);
                        out << "    sw t0, " << argSlot << "(sp)\n";
                    }
                }
                out << "    addi a0, sp, " << off << "\n";
                int intArgIdx = 1;
                int floatArgIdx = 0;
                for (size_t i = 0; i < call->args.size() && i < 7; ++i) {
                    int argSlot = (i + 1) * 4;
                    if (isFloatExpr(call->args[i])) {
                        if (floatArgIdx < 8) {
                            out << "    flw fa" << floatArgIdx++ << ", " << argSlot << "(sp)\n";
                        }
                    } else {
                        if (intArgIdx < 8) {
                            out << "    lw a" << intArgIdx++ << ", " << argSlot << "(sp)\n";
                        }
                    }
                }
                out << "    call " << clsName << "_" << clsName << "\n";
            } else if (!v->initExpr && functionReturnTypes.count(clsName + "_" + clsName)) {
                // Default constructor call
                out << "    addi a0, sp, " << off << "\n";
                out << "    call " << clsName << "_" << clsName << "\n";
            } else if (v->initExpr) {
                // Other initialization
                emitExpr(v->initExpr, "t0", out, varOffsets);
                out << "    sw t0, " << off << "(sp)\n";
            }
        } else if (v->initExpr) {
            if (v->type.isFloat()) {
                if (isFloatExpr(v->initExpr)) {
                    emitExpr(v->initExpr, "ft0", out, varOffsets);
                } else {
                    emitExpr(v->initExpr, "t0", out, varOffsets);
                    out << "    fcvt.s.w ft0, t0\n";
                }
                out << "    fsw ft0, " << off << "(sp)\n";
            } else {
                if (isFloatExpr(v->initExpr)) {
                    emitExpr(v->initExpr, "ft0", out, varOffsets);
                    out << "    fcvt.w.s t0, ft0\n";
                } else {
                    emitExpr(v->initExpr, "t0", out, varOffsets);
                }
                out << "    sw t0, " << off << "(sp)\n";
            }
        }
    } else if (auto e = ast_cast<ExprStmt>(stmt)) {
        if (isFloatExpr(e->expr)) {
            emitExpr(e->expr, "ft0", out, varOffsets);
        } else {
            emitExpr(e->expr, "t0", out, varOffsets);
        }
    } else if (auto r = ast_cast<ReturnStmt>(stmt)) {
        bool hasVal = (r->expr != nullptr);
        if (resultValue(currentFuncReturnType)) {
            if (!hasVal || !isResultExpr(r->expr)) return fail("expected Result return value");
            emitExpr(r->expr, "a0", out, varOffsets);
            return emitResultReturn(out, varOffsets);
        }
        if (hasVal && isResultExpr(r->expr)) return fail("cannot return a Result as a scalar");
        if (hasVal) {
            if (currentFuncReturnType.isFloat()) {
                if (isFloatExpr(r->expr)) {
                    emitExpr(r->expr, "fa0", out, varOffsets);
                } else {
                    emitExpr(r->expr, "t0", out, varOffsets);
                    out << "    fcvt.s.w fa0, t0\n";
                }
            } else {
                if (isFloatExpr(r->expr)) {
                    emitExpr(r->expr, "ft0", out, varOffsets);
                    out << "    fcvt.w.s a0, ft0\n";
                } else {
                    emitExpr(r->expr, "a0", out, varOffsets);
                }
            }
        }
        if (!currentDefers.empty()) {
            if (hasVal) {
                if (currentFuncReturnType.isFloat()) {
                    out << "    fsw fa0, " << varOffsets.at(".return") << "(sp)\n";
                } else {
                    out << "    sw a0, " << varOffsets.at(".return") << "(sp)\n";
                }
            }
            emitCleanup(0, out, varOffsets);
            if (hasVal) {
                if (currentFuncReturnType.isFloat()) {
                    out << "    flw fa0, " << varOffsets.at(".return") << "(sp)\n";
                } else {
                    out << "    lw a0, " << varOffsets.at(".return") << "(sp)\n";
                }
            }
        }
        out << "    jal zero, .Lret_" << currentFunc << "\n";
    } else if (auto def = ast_cast<DeferStmt>(stmt)) {
        currentDefers.push_back(def->stmt);
    } else if (auto b = ast_cast<BlockStmt>(stmt)) {
        size_t base = currentDefers.size();
        for (const auto& s : b->statements) emitStmt(s, out, varOffsets);
        emitCleanup(base, out, varOffsets);
        currentDefers.resize(base);
    } else if (auto ifs = ast_cast<IfStmt>(stmt)) {
        std::string lblElse = newLabel("else");
        std::string lblEnd = newLabel("ifend");

        emitTruth(ifs->cond, out, varOffsets, 0);
        out << "    beq t0, zero, " << lblElse << "\n";
        emitStmt(ifs->thenBranch, out, varOffsets);
        out << "    jal zero, " << lblEnd << "\n";
        out << lblElse << ":\n";
        if (ifs->elseBranch) {
            emitStmt(ifs->elseBranch, out, varOffsets);
        }
        out << lblEnd << ":\n";
    } else if (ast_cast<BreakStmt>(stmt) || ast_cast<ContinueStmt>(stmt)) {
        bool next = bool(ast_cast<ContinueStmt>(stmt));
        for (auto it = jumps.rbegin(); it != jumps.rend(); ++it) {
            if (next && it->next.empty()) continue;
            auto target = next ? it->next : it->exit;
            emitCleanup(it->deferBase, out, varOffsets);
            out << "    jal zero, " << target << "\n";
            return;
        }
        return fail(next ? "continue outside loop" : "break outside loop or switch");
    } else if (auto sw = ast_cast<SwitchStmt>(stmt)) {
        auto end = newLabel("switch_end");
        auto fallback = end;
        std::vector<std::string> labels;
        emitExpr(sw->selector, "t0", out, varOffsets);
        out << "    sw t0, 0(sp)\n";
        for (const auto& arm : sw->arms) {
            labels.push_back(newLabel("case"));
            if (!arm.match) {
                fallback = labels.back();
                continue;
            }
            emitExpr(arm.match, "t0", out, varOffsets, 1);
            out << "    lw t1, 0(sp)\n    beq t0, t1, " << labels.back() << "\n";
        }
        out << "    jal zero, " << fallback << "\n";
        jumps.push_back({end, "", currentDefers.size()});
        for (size_t i = 0; i < labels.size(); ++i) {
            out << labels[i] << ":\n";
            emitStmt(sw->arms[i].body, out, varOffsets);
        }
        jumps.pop_back();
        out << end << ":\n";
    } else if (auto wh = ast_cast<WhileStmt>(stmt)) {
        auto body = newLabel("while_body"), test = newLabel("while_test"), end = newLabel("while_end");
        if (!wh->postTest) out << "    jal zero, " << test << "\n";
        out << body << ":\n";
        jumps.push_back({end, test, currentDefers.size()});
        emitStmt(wh->body, out, varOffsets);
        jumps.pop_back();
        out << test << ":\n";
        emitTruth(wh->cond, out, varOffsets, 0);
        out << "    bne t0, zero, " << body << "\n" << end << ":\n";
    } else if (auto fr = ast_cast<ForStmt>(stmt)) {
        auto start = newLabel("for_start"), step = newLabel("for_step"), end = newLabel("for_end");
        if (fr->init) emitStmt(fr->init, out, varOffsets);
        out << start << ":\n";
        if (fr->cond) {
            emitTruth(fr->cond, out, varOffsets, 0);
            out << "    beq t0, zero, " << end << "\n";
        }
        jumps.push_back({end, step, currentDefers.size()});
        emitStmt(fr->body, out, varOffsets);
        jumps.pop_back();
        out << step << ":\n";
        if (fr->step) emitExpr(fr->step, "t0", out, varOffsets);
        out << "    jal zero, " << start << "\n" << end << ":\n";
    } else if (auto each = ast_cast<ForeachStmt>(stmt)) {
        auto source = ast_cast<VarExpr>(each->range);
        if (!source || !currentVarTypes.count(source->name))
            return fail("foreach requires a named fixed array");
        auto type = currentVarTypes.at(source->name);
        int count = type.arraySize;
        if (arrayLengths.count(source->name)) {
            count = arrayLengths.at(source->name);
            --type.pointerLevel;
        }
        type.arraySize = 0;
        if (!count || type.kind != each->type.kind || type.isPointer() ||
            each->type.isPointer() || each->type.isArray() ||
            (!type.isInteger() && !type.isFloat()) || getElemSize(type) > 4)
            return fail("foreach requires matching RV32 scalar array elements");
        const auto key = iterators.at(each.get());
        int index = varOffsets.at(key), item = varOffsets.at(key + "_item");
        auto start = newLabel("each"), step = newLabel("each_step"), end = newLabel("each_end");
        out << "    sw zero, " << index << "(sp)\n" << start << ":\n";
        emitExpr(each->range, "t0", out, varOffsets);
        out << "    lw t1, " << index << "(sp)\n    li t2, " << count << "\n";
        out << "    bge t1, t2, " << end << "\n";
        int size = getElemSize(type);
        if (size != 1) out << "    slli t1, t1, " << (size == 2 ? 1 : 2) << "\n";
        const char* load = size == 4 ? "lw" : size == 2 ? (type.kind == TypeKind::I16 ? "lh" : "lhu")
                                                       : (type.kind == TypeKind::I8 ? "lb" : "lbu");
        out << "    add t0, t0, t1\n    " << load << " t0, 0(t0)\n    sw t0, " << item << "(sp)\n";
        auto offsets = varOffsets;
        auto types = currentVarTypes;
        offsets[each->name] = item;
        currentVarTypes[each->name] = type;
        jumps.push_back({end, step, currentDefers.size()});
        emitStmt(each->body, out, offsets);
        jumps.pop_back();
        currentVarTypes = std::move(types);
        out << step << ":\n    lw t0, " << index << "(sp)\n    addi t0, t0, 1\n";
        out << "    sw t0, " << index << "(sp)\n    jal zero, " << start << "\n" << end << ":\n";

    }
}

// RHS is in t0. Use the already computed address so that a[i++] op= rhs
// advances the index once, even when the address itself requires a call.
static void emitCompound(std::stringstream& out, const std::string& op,
                         int offset, const char* base, int width = 4) {
    if (op == "=") return;
    static constexpr std::pair<const char*, const char*> operations[] = {
        {"+=", "add"}, {"-=", "sub"}, {"*=", "mul"}, {"/=", "div"}, {"%=", "rem"},
        {"&=", "and"}, {"|=", "or"}, {"^=", "xor"}, {"<<=", "sll"}, {">>=", "sra"}
    };
    const char* load = width == 1 ? "lbu" : width == 2 ? "lhu" : "lw";
    out << "    " << load << " t2, " << offset << "(" << base << ")\n";
    for (const auto& operation : operations) {
        if (op == operation.first) {
            out << "    " << operation.second << " t0, t2, t0\n";
            return;
        }
    }
}

void CodegenRISCV::emitExpr(const std::shared_ptr<Expr>& expr, const std::string& targetReg,
                            std::stringstream& out, std::unordered_map<std::string, int>& varOffsets,
                            int depth) {
    if (!expr || !diagnostic.empty()) return;

    if (auto lit = ast_cast<LiteralExpr>(expr)) {
        if (lit->litKind == LiteralKind::Int) {
            if (targetReg[0] == 'f') {
                out << "    li t0, " << lit->intVal << "\n";
                out << "    fcvt.s.w " << targetReg << ", t0\n";
            } else {
                if (lit->intVal >= -2048 && lit->intVal <= 2047) {
                    out << "    addi " << targetReg << ", zero, " << lit->intVal << "\n";
                } else {
                    out << "    li " << targetReg << ", " << lit->intVal << "\n";
                }
            }
        } else if (lit->litKind == LiteralKind::Float) {
            float f = (float)lit->floatVal;
            uint32_t bits = 0;
            std::memcpy(&bits, &f, 4);
            out << "    li t0, " << (int32_t)bits << "\n";
            if (targetReg[0] == 'f') {
                out << "    fmv.w.x " << targetReg << ", t0\n";
            } else {
                out << "    addi " << targetReg << ", t0, 0\n";
            }
        } else if (lit->litKind == LiteralKind::Bool) {
            int val = (lit->strVal == "true") ? 1 : 0;
            out << "    addi " << targetReg << ", zero, " << val << "\n";
        } else if (lit->litKind == LiteralKind::Null) {
            out << "    addi " << targetReg << ", zero, 0\n";
        } else if (lit->litKind == LiteralKind::String) {
            std::string lbl = getOrCreateString(lit->strVal);
            out << "    la " << targetReg << ", " << lbl << "\n";
        }
    } else if (auto v = ast_cast<VarExpr>(expr)) {
        auto it = varOffsets.find(v->name);
        if (it != varOffsets.end()) {
            auto vtIt = currentVarTypes.find(v->name);
            if (vtIt != currentVarTypes.end()) {
                if (vtIt->second.isFloat()) {
                    if (targetReg[0] == 'f') {
                        out << "    flw " << targetReg << ", " << it->second << "(sp)\n";
                    } else {
                        out << "    flw ft0, " << it->second << "(sp)\n";
                        out << "    fcvt.w.s " << targetReg << ", ft0\n";
                    }
                    return;
                }
                if (resultValue(vtIt->second) || (vtIt->second.kind == TypeKind::Custom && !vtIt->second.isPointer()) || vtIt->second.isArray()) {
                    out << "    addi " << targetReg << ", sp, " << it->second << "\n";
                    return;
                }
            }
            if (targetReg[0] == 'f') {
                out << "    lw t0, " << it->second << "(sp)\n";
                out << "    fcvt.s.w " << targetReg << ", t0\n";
            } else {
                out << "    lw " << targetReg << ", " << it->second << "(sp)\n";
            }
        } else if ([&]() -> bool {
            if (functionReturnTypes.count(v->name)) return true;
            if (!currentFunc.empty()) {
                size_t us = currentFunc.rfind('_');
                if (us != std::string::npos && functionReturnTypes.count(currentFunc.substr(0, us + 1) + v->name)) return true;
                size_t fs = currentFunc.find('_');
                if (fs != std::string::npos && functionReturnTypes.count(currentFunc.substr(0, fs + 1) + v->name)) return true;
            }
            return false;
        }()) {
            std::string fName = v->name;
            if (!functionReturnTypes.count(fName) && !currentFunc.empty()) {
                size_t us = currentFunc.rfind('_');
                if (us != std::string::npos && functionReturnTypes.count(currentFunc.substr(0, us + 1) + v->name)) {
                    fName = currentFunc.substr(0, us + 1) + v->name;
                } else {
                    size_t fs = currentFunc.find('_');
                    if (fs != std::string::npos && functionReturnTypes.count(currentFunc.substr(0, fs + 1) + v->name)) {
                        fName = currentFunc.substr(0, fs + 1) + v->name;
                    }
                }
            }
            out << "    la " << targetReg << ", " << fName << "\n";
            return;
        } else if ([&]() -> bool {
            std::string cand = v->name;
            if (globalVars.count(cand)) return true;
            if (!currentFunc.empty()) {
                size_t us = currentFunc.rfind('_');
                if (us != std::string::npos && globalVars.count(currentFunc.substr(0, us + 1) + v->name)) return true;
                size_t fs = currentFunc.find('_');
                if (fs != std::string::npos && globalVars.count(currentFunc.substr(0, fs + 1) + v->name)) return true;
            }
            return false;
        }()) {
            std::string gName = v->name;
            if (!globalVars.count(gName) && !currentFunc.empty()) {
                size_t us = currentFunc.rfind('_');
                if (us != std::string::npos && globalVars.count(currentFunc.substr(0, us + 1) + v->name)) {
                    gName = currentFunc.substr(0, us + 1) + v->name;
                } else {
                    size_t fs = currentFunc.find('_');
                    if (fs != std::string::npos && globalVars.count(currentFunc.substr(0, fs + 1) + v->name)) {
                        gName = currentFunc.substr(0, fs + 1) + v->name;
                    }
                }
            }
            if (resultValue(globalVars[gName]->type)) {
                out << "    la " << targetReg << ", " << gName << "\n";
                return;
            }
            bool isFloatVar = globalVars[gName]->type.isFloat();
            out << "    la t1, " << gName << "\n";
            if (isFloatVar && targetReg[0] == 'f') {
                out << "    flw " << targetReg << ", 0(t1)\n";
            } else {
                out << "    lw " << targetReg << ", 0(t1)\n";
            }
            return;
        } else if (!currentClass.empty()) {
            auto sit = structs.find(currentClass);
            if (sit != structs.end()) {
                auto fit = sit->second.fields.find(v->name);
                if (fit != sit->second.fields.end()) {
                    int mOffset = fit->second.offset;
                    bool isFieldFloat = fit->second.type.isFloat();
                    out << "    lw t1, " << varOffsets["this"] << "(sp)\n";
                    if (isFieldFloat && targetReg[0] == 'f') {
                        out << "    flw " << targetReg << ", " << mOffset << "(t1)\n";
                    } else {
                        out << "    lw " << targetReg << ", " << mOffset << "(t1)\n";
                    }
                    return;
                }
            }
            out << "    # unknown variable " << v->name << "\n";
            out << "    addi " << targetReg << ", zero, 0\n";
        } else {
            out << "    # unknown variable " << v->name << "\n";
            out << "    addi " << targetReg << ", zero, 0\n";
        }
    } else if (auto mem = ast_cast<MemberExpr>(expr)) {
        std::string qname = getQualifiedNameFromMember(mem);
        if (!qname.empty() && globalVars.count(qname)) {
            bool isFloatVar = globalVars[qname]->type.isFloat();
            out << "    la t1, " << qname << "\n";
            if (isFloatVar && targetReg[0] == 'f') {
                out << "    flw " << targetReg << ", 0(t1)\n";
            } else {
                out << "    lw " << targetReg << ", 0(t1)\n";
            }
            return;
        }
        if (mem->isArrow) {
            emitExpr(mem->target, "t0", out, varOffsets, depth);
            int mOffset = 0;
            bool isFieldFloat = false;
            if (auto targetVar = ast_cast<VarExpr>(mem->target)) {
                if (targetVar->name == "this") {
                    auto sit = structs.find(currentClass);
                    if (sit != structs.end()) {
                        auto fit = sit->second.fields.find(mem->member);
                        if (fit != sit->second.fields.end()) {
                            mOffset = fit->second.offset;
                            isFieldFloat = fit->second.type.isFloat();
                        }
                    }
                } else {
                    std::string resolvedTargetClass;
                    auto vtIt = currentVarTypes.find(targetVar->name);
                    if (vtIt != currentVarTypes.end()) {
                        resolvedTargetClass = resolveClassName(vtIt->second.name);
                    } else if (!currentClass.empty() && structs.count(currentClass) && structs[currentClass].fields.count(targetVar->name)) {
                        resolvedTargetClass = resolveClassName(structs[currentClass].fields[targetVar->name].type.name);
                    } else {
                        std::string gName = targetVar->name;
                        if (!globalVars.count(gName) && !currentFunc.empty()) {
                            size_t us = currentFunc.rfind('_');
                            if (us != std::string::npos && globalVars.count(currentFunc.substr(0, us + 1) + targetVar->name)) {
                                gName = currentFunc.substr(0, us + 1) + targetVar->name;
                            } else {
                                size_t fs = currentFunc.find('_');
                                if (fs != std::string::npos && globalVars.count(currentFunc.substr(0, fs + 1) + targetVar->name)) {
                                    gName = currentFunc.substr(0, fs + 1) + targetVar->name;
                                }
                            }
                        }
                        if (globalVars.count(gName)) {
                            resolvedTargetClass = resolveClassName(globalVars[gName]->type.name);
                        }
                    }
                    if (!resolvedTargetClass.empty()) {
                        auto sit = structs.find(resolvedTargetClass);
                        if (sit != structs.end()) {
                            auto fit = sit->second.fields.find(mem->member);
                            if (fit != sit->second.fields.end()) {
                                mOffset = fit->second.offset;
                                isFieldFloat = fit->second.type.isFloat();
                            }
                        }
                    }
                }
            }
            if (isFieldFloat && targetReg[0] == 'f') {
                out << "    flw " << targetReg << ", " << mOffset << "(t0)\n";
            } else {
                out << "    lw " << targetReg << ", " << mOffset << "(t0)\n";
            }
        } else {
            if (auto targetVar = ast_cast<VarExpr>(mem->target)) {
                if (targetVar->name == "this") {
                    auto sit = structs.find(currentClass);
                    int mOffset = 0;
                    bool isFieldFloat = false;
                    if (sit != structs.end()) {
                        auto fit = sit->second.fields.find(mem->member);
                        if (fit != sit->second.fields.end()) {
                            mOffset = fit->second.offset;
                            isFieldFloat = fit->second.type.isFloat();
                        }
                    }
                    out << "    lw t0, " << varOffsets["this"] << "(sp)\n";
                    if (isFieldFloat && targetReg[0] == 'f') {
                        out << "    flw " << targetReg << ", " << mOffset << "(t0)\n";
                    } else {
                        out << "    lw " << targetReg << ", " << mOffset << "(t0)\n";
                    }
                } else {
                    auto vtIt = currentVarTypes.find(targetVar->name);
                    int mOffset = 0;
                    bool isFieldFloat = false;
                    if (vtIt != currentVarTypes.end()) {
                        auto sit = structs.find(resolveClassName(vtIt->second.name));
                        if (sit != structs.end()) {
                            auto fit = sit->second.fields.find(mem->member);
                            if (fit != sit->second.fields.end()) {
                                mOffset = fit->second.offset;
                                isFieldFloat = fit->second.type.isFloat();
                            }
                        }
                    } else if (globalVars.count(targetVar->name)) {
                        auto sit = structs.find(resolveClassName(globalVars[targetVar->name]->type.name));
                        if (sit != structs.end()) {
                            auto fit = sit->second.fields.find(mem->member);
                            if (fit != sit->second.fields.end()) {
                                mOffset = fit->second.offset;
                                isFieldFloat = fit->second.type.isFloat();
                            }
                        }
                    }
                    int totalOff = varOffsets[targetVar->name] + mOffset;
                    if (isFieldFloat && targetReg[0] == 'f') {
                        out << "    flw " << targetReg << ", " << totalOff << "(sp)\n";
                    } else {
                        out << "    lw " << targetReg << ", " << totalOff << "(sp)\n";
                    }
                }
            } else {
                emitExpr(mem->target, "t0", out, varOffsets, depth);
                out << "    lw " << targetReg << ", 0(t0)\n";
            }
        }
    } else if (auto idx = ast_cast<IndexExpr>(expr)) {
        int scratchOffset = depth * 4;
        int esize = 4;
        if (auto targetVar = ast_cast<VarExpr>(idx->target)) {
            auto vtIt = currentVarTypes.find(targetVar->name);
            if (vtIt != currentVarTypes.end()) {
                esize = getElemSize(vtIt->second);
                if ((vtIt->second.kind == TypeKind::Custom && !vtIt->second.isPointer()) || vtIt->second.isArray()) {
                    int off = varOffsets[targetVar->name];
                    out << "    addi t0, sp, " << off << "\n";
                } else {
                    emitExpr(idx->target, "t0", out, varOffsets, depth);
                }
            } else if (!currentClass.empty()) {
                auto sit = structs.find(currentClass);
                if (sit != structs.end()) {
                    auto fit = sit->second.fields.find(targetVar->name);
                    if (fit != sit->second.fields.end()) {
                        esize = getElemSize(fit->second.type);
                    }
                }
                emitExpr(idx->target, "t0", out, varOffsets, depth);
            } else if (globalVars.count(targetVar->name)) {
                esize = getElemSize(globalVars[targetVar->name]->type);
                emitExpr(idx->target, "t0", out, varOffsets, depth);
            } else {
                emitExpr(idx->target, "t0", out, varOffsets, depth);
            }
        } else if (auto mem = ast_cast<MemberExpr>(idx->target)) {
            if (auto targetVar = ast_cast<VarExpr>(mem->target)) {
                std::string cls;
                if (targetVar->name == "this") {
                    cls = currentClass;
                } else {
                    auto vtIt = currentVarTypes.find(targetVar->name);
                    if (vtIt != currentVarTypes.end()) cls = resolveClassName(vtIt->second.name);
                }
                if (!cls.empty()) {
                    auto sit = structs.find(cls);
                    if (sit != structs.end()) {
                        auto fit = sit->second.fields.find(mem->member);
                        if (fit != sit->second.fields.end()) {
                            esize = getElemSize(fit->second.type);
                        }
                    }
                }
            }
            emitExpr(idx->target, "t0", out, varOffsets, depth);
        } else {
            emitExpr(idx->target, "t0", out, varOffsets, depth);
        }

        out << "    sw t0, " << scratchOffset << "(sp)\n";
        emitExpr(idx->index, "t1", out, varOffsets, depth + 1);
        out << "    lw t0, " << scratchOffset << "(sp)\n";

        if (esize == 1) {
            out << "    add t0, t0, t1\n";
            out << "    lbu " << targetReg << ", 0(t0)\n";
        } else if (esize == 2) {
            out << "    slli t1, t1, 1\n";
            out << "    add t0, t0, t1\n";
            out << "    lh " << targetReg << ", 0(t0)\n";
        } else {
            out << "    slli t1, t1, 2\n";
            out << "    add t0, t0, t1\n";
            if (targetReg[0] == 'f') {
                out << "    flw " << targetReg << ", 0(t0)\n";
            } else {
                out << "    lw " << targetReg << ", 0(t0)\n";
            }
        }
    } else if (auto u = ast_cast<UnaryExpr>(expr)) {
        if (u->op == "&") {
            if (auto targetVar = ast_cast<VarExpr>(u->operand)) {
                int off = varOffsets[targetVar->name];
                out << "    addi " << targetReg << ", sp, " << off << "\n";
            } else if (auto mem = ast_cast<MemberExpr>(u->operand)) {
                if (auto targetVar = ast_cast<VarExpr>(mem->target)) {
                    auto vtIt = currentVarTypes.find(targetVar->name);
                    int mOffset = 0;
                    if (vtIt != currentVarTypes.end()) {
                        auto sit = structs.find(vtIt->second.name);
                        if (sit != structs.end()) {
                            auto fit = sit->second.fields.find(mem->member);
                            if (fit != sit->second.fields.end()) mOffset = fit->second.offset;
                        }
                    }
                    int totalOff = varOffsets[targetVar->name] + mOffset;
                    out << "    addi " << targetReg << ", sp, " << totalOff << "\n";
                }
            }
        } else if (u->op == "*") {
            emitExpr(u->operand, targetReg, out, varOffsets, depth);
            out << "    lw " << targetReg << ", 0(" << targetReg << ")\n";
        } else if (u->op == "-") {
            if (isFloatExpr(u->operand)) {
                emitExpr(u->operand, "ft0", out, varOffsets, depth);
                out << "    fsgnjn.s " << targetReg << ", ft0, ft0\n";
            } else {
                emitExpr(u->operand, targetReg, out, varOffsets, depth);
                out << "    sub " << targetReg << ", zero, " << targetReg << "\n";
            }
        } else if (u->op == "!") {
            emitExpr(u->operand, targetReg, out, varOffsets, depth);
            out << "    seqz " << targetReg << ", " << targetReg << "\n";
        } else if (u->op == "~") {
            emitExpr(u->operand, targetReg, out, varOffsets, depth);
            out << "    not " << targetReg << ", " << targetReg << "\n";
        } else if (u->op == "++" || u->op == "--") {
            auto var = ast_cast<VarExpr>(u->operand);
            if (!var) return fail("increment requires a variable");
            std::string address;
            if (varOffsets.count(var->name)) {
                address = std::to_string(varOffsets.at(var->name)) + "(sp)";
            } else if (!currentClass.empty() && structs.at(currentClass).fields.count(var->name)) {
                out << "    lw t1, " << varOffsets.at("this") << "(sp)\n";
                address = std::to_string(structs.at(currentClass).fields.at(var->name).offset) + "(t1)";
            } else if (globalVars.count(var->name)) {
                out << "    la t1, " << var->name << "\n";
                address = "0(t1)";
            } else return fail("unknown increment target " + var->name);
            out << "    lw t0, " << address << "\n";
            out << "    addi t2, t0, " << (u->op == "++" ? 1 : -1) << "\n";
            out << "    sw t2, " << address << "\n";
            out << "    addi " << targetReg << ", " << (u->isPrefix ? "t2" : "t0") << ", 0\n";
        }
    } else if (auto choice = ast_cast<ConditionalExpr>(expr)) {
        auto other = newLabel("otherwise"), end = newLabel("choice_end");
        emitTruth(choice->cond, out, varOffsets, depth);
        out << "    beq t0, zero, " << other << "\n";
        emitExpr(choice->yes, targetReg, out, varOffsets, depth);
        out << "    jal zero, " << end << "\n" << other << ":\n";
        emitExpr(choice->no, targetReg, out, varOffsets, depth);
        out << end << ":\n";
    } else if (auto bin = ast_cast<BinaryExpr>(expr)) {
        if (bin->op == "&&" || bin->op == "||") {
            auto end = newLabel("logical_end");
            emitTruth(bin->left, out, varOffsets, depth);
            out << (bin->op == "&&" ? "    beq" : "    bne") << " t0, zero, " << end << "\n";
            emitTruth(bin->right, out, varOffsets, depth);
            out << end << ":\n    snez t0, t0\n";
            if (targetReg[0] == 'f') out << "    fcvt.s.w " << targetReg << ", t0\n";
            else if (targetReg != "t0") out << "    addi " << targetReg << ", t0, 0\n";
            return;
        }
        if (isFloatExpr(bin->left) || isFloatExpr(bin->right)) {
            int scratchOffset = depth * 4;
            emitExpr(bin->left, "ft0", out, varOffsets, depth);
            out << "    fsw ft0, " << scratchOffset << "(sp)\n";
            emitExpr(bin->right, "ft1", out, varOffsets, depth + 1);
            out << "    flw ft0, " << scratchOffset << "(sp)\n";

            const std::string& op = bin->op;
            if (op == "+") {
                out << "    fadd.s " << targetReg << ", ft0, ft1\n";
            } else if (op == "-") {
                out << "    fsub.s " << targetReg << ", ft0, ft1\n";
            } else if (op == "*") {
                out << "    fmul.s " << targetReg << ", ft0, ft1\n";
            } else if (op == "/") {
                out << "    fdiv.s " << targetReg << ", ft0, ft1\n";
            } else if (op == "<") {
                out << "    flt.s " << targetReg << ", ft0, ft1\n";
            } else if (op == "<=") {
                out << "    fle.s " << targetReg << ", ft0, ft1\n";
            } else if (op == ">") {
                out << "    flt.s " << targetReg << ", ft1, ft0\n";
            } else if (op == ">=") {
                out << "    fle.s " << targetReg << ", ft1, ft0\n";
            } else if (op == "==") {
                out << "    feq.s " << targetReg << ", ft0, ft1\n";
            } else if (op == "!=") {
                out << "    feq.s t2, ft0, ft1\n";
                out << "    xori " << targetReg << ", t2, 1\n";
            }
            return;
        }

        // 1. Constant Folding: Both operands are integer literals
        auto litL = ast_cast<LiteralExpr>(bin->left);
        auto litR = ast_cast<LiteralExpr>(bin->right);
        if (litL && litR && litL->litKind == LiteralKind::Int && litR->litKind == LiteralKind::Int) {
            int64_t l = litL->intVal;
            int64_t r = litR->intVal;
            int64_t res = 0;
            const std::string& op = bin->op;
            if (op == "+") res = l + r;
            else if (op == "-") res = l - r;
            else if (op == "*") res = l * r;
            else if (op == "/" && r != 0) res = l / r;
            else if (op == "%" && r != 0) res = l % r;
            else if (op == "&") res = l & r;
            else if (op == "|") res = l | r;
            else if (op == "^") res = l ^ r;
            else if (op == "<<") res = l << r;
            else if (op == ">>") res = l >> r;
            else if (op == "<") res = (l < r) ? 1 : 0;
            else if (op == ">") res = (l > r) ? 1 : 0;
            else if (op == "<=") res = (l <= r) ? 1 : 0;
            else if (op == ">=") res = (l >= r) ? 1 : 0;
            else if (op == "==") res = (l == r) ? 1 : 0;
            else if (op == "!=") res = (l != r) ? 1 : 0;
            if (res >= -2048 && res <= 2047) {
                out << "    addi " << targetReg << ", zero, " << res << "\n";
            } else {
                out << "    li " << targetReg << ", " << res << "\n";
            }
            return;
        }

        // 2. Immediate Optimization: Right operand is integer literal
        if (litR && litR->litKind == LiteralKind::Int) {
            int64_t val = litR->intVal;
            const std::string& op = bin->op;
            if (op == "+" && val >= -2048 && val <= 2047) {
                emitExpr(bin->left, targetReg, out, varOffsets, depth);
                out << "    addi " << targetReg << ", " << targetReg << ", " << val << "\n";
                return;
            } else if (op == "-" && (-val) >= -2048 && (-val) <= 2047) {
                emitExpr(bin->left, targetReg, out, varOffsets, depth);
                out << "    addi " << targetReg << ", " << targetReg << ", " << (-val) << "\n";
                return;
            } else if (op == "<<" && val >= 0 && val <= 31) {
                emitExpr(bin->left, targetReg, out, varOffsets, depth);
                out << "    slli " << targetReg << ", " << targetReg << ", " << val << "\n";
                return;
            } else if (op == ">>" && val >= 0 && val <= 31) {
                emitExpr(bin->left, targetReg, out, varOffsets, depth);
                out << "    srai " << targetReg << ", " << targetReg << ", " << val << "\n";
                return;
            } else if (op == "&" && val >= -2048 && val <= 2047) {
                emitExpr(bin->left, targetReg, out, varOffsets, depth);
                out << "    andi " << targetReg << ", " << targetReg << ", " << val << "\n";
                return;
            } else if (op == "|" && val >= -2048 && val <= 2047) {
                emitExpr(bin->left, targetReg, out, varOffsets, depth);
                out << "    ori " << targetReg << ", " << targetReg << ", " << val << "\n";
                return;
            } else if (op == "^" && val >= -2048 && val <= 2047) {
                emitExpr(bin->left, targetReg, out, varOffsets, depth);
                out << "    xori " << targetReg << ", " << targetReg << ", " << val << "\n";
                return;
            } else if (op == "<" && val >= -2048 && val <= 2047) {
                emitExpr(bin->left, targetReg, out, varOffsets, depth);
                out << "    slti " << targetReg << ", " << targetReg << ", " << val << "\n";
                return;
            }
        }

        int scratchOffset = depth * 4;
        emitExpr(bin->left, "t0", out, varOffsets, depth);
        out << "    sw t0, " << scratchOffset << "(sp)\n";
        emitExpr(bin->right, "t1", out, varOffsets, depth + 1);
        out << "    lw t0, " << scratchOffset << "(sp)\n";

        const std::string& op = bin->op;
        if (op == "+") {
            out << "    add " << targetReg << ", t0, t1\n";
        } else if (op == "-") {
            out << "    sub " << targetReg << ", t0, t1\n";
        } else if (op == "*") {
            out << "    mul " << targetReg << ", t0, t1\n";
        } else if (op == "/") {
            out << "    div " << targetReg << ", t0, t1\n";
        } else if (op == "%") {
            out << "    rem " << targetReg << ", t0, t1\n";
        } else if (op == "&") {
            out << "    and " << targetReg << ", t0, t1\n";
        } else if (op == "|") {
            out << "    or " << targetReg << ", t0, t1\n";
        } else if (op == "^") {
            out << "    xor " << targetReg << ", t0, t1\n";
        } else if (op == "<<") {
            out << "    sll " << targetReg << ", t0, t1\n";
        } else if (op == ">>") {
            out << "    sra " << targetReg << ", t0, t1\n";
        } else if (op == "<") {
            out << "    slt " << targetReg << ", t0, t1\n";
        } else if (op == ">") {
            out << "    slt " << targetReg << ", t1, t0\n";
        } else if (op == "<=") {
            out << "    slt t2, t1, t0\n";
            out << "    xori " << targetReg << ", t2, 1\n";
        } else if (op == ">=") {
            out << "    slt t2, t0, t1\n";
            out << "    xori " << targetReg << ", t2, 1\n";
        } else if (op == "==") {
            out << "    sub t2, t0, t1\n";
            out << "    seqz " << targetReg << ", t2\n";
        } else if (op == "!=") {
            out << "    sub t2, t0, t1\n";
            out << "    snez " << targetReg << ", t2\n";
        }
    } else if (auto asgn = ast_cast<AssignExpr>(expr)) {
        if (auto v = ast_cast<VarExpr>(asgn->target)) {
            auto it = varOffsets.find(v->name);
            if (it != varOffsets.end() && resultValue(currentVarTypes.at(v->name))) {
                if (asgn->op != "=" || !isResultExpr(asgn->value)) return fail("invalid Result assignment");
                emitExpr(asgn->value, "t0", out, varOffsets, depth);
                copyResult(out, "t0", it->second);
                out << "    addi " << targetReg << ", sp, " << it->second << "\n";
                return;
            }
            if (it == varOffsets.end() && !currentClass.empty()) {
                auto sit = structs.find(currentClass);
                if (sit != structs.end()) {
                    auto fit = sit->second.fields.find(v->name);
                    if (fit != sit->second.fields.end()) {
                        int mOffset = fit->second.offset;
                        bool isFieldFloat = fit->second.type.isFloat();
                        if (isFieldFloat) {
                            if (isFloatExpr(asgn->value)) {
                                emitExpr(asgn->value, "ft0", out, varOffsets, depth);
                            } else {
                                emitExpr(asgn->value, "t0", out, varOffsets, depth);
                                out << "    fcvt.s.w ft0, t0\n";
                            }
                            out << "    lw t1, " << varOffsets["this"] << "(sp)\n";
                            if (asgn->op == "+=") {
                                out << "    flw ft1, " << mOffset << "(t1)\n";
                                out << "    fadd.s ft0, ft1, ft0\n";
                            } else if (asgn->op == "-=") {
                                out << "    flw ft1, " << mOffset << "(t1)\n";
                                out << "    fsub.s ft0, ft1, ft0\n";
                            } else if (asgn->op == "*=") {
                                out << "    flw ft1, " << mOffset << "(t1)\n";
                                out << "    fmul.s ft0, ft1, ft0\n";
                            } else if (asgn->op == "/=") {
                                out << "    flw ft1, " << mOffset << "(t1)\n";
                                out << "    fdiv.s ft0, ft1, ft0\n";
                            }
                            out << "    fsw ft0, " << mOffset << "(t1)\n";
                            if (targetReg != "ft0" && targetReg[0] == 'f') {
                                out << "    fsgnj.s " << targetReg << ", ft0, ft0\n";
                            }
                            return;
                        }

                        emitExpr(asgn->value, "t0", out, varOffsets, depth);
                        out << "    lw t1, " << varOffsets["this"] << "(sp)\n";
                        emitCompound(out, asgn->op, mOffset, "t1");
                        out << "    sw t0, " << mOffset << "(t1)\n";
                        if (targetReg != "t0") {
                            out << "    addi " << targetReg << ", t0, 0\n";
                        }
                        return;
                    }
                }
            }

            std::string gName = v->name;
            if (!globalVars.count(gName) && !currentFunc.empty()) {
                size_t us = currentFunc.rfind('_');
                if (us != std::string::npos && globalVars.count(currentFunc.substr(0, us + 1) + v->name)) {
                    gName = currentFunc.substr(0, us + 1) + v->name;
                } else {
                    size_t fs = currentFunc.find('_');
                    if (fs != std::string::npos && globalVars.count(currentFunc.substr(0, fs + 1) + v->name)) {
                        gName = currentFunc.substr(0, fs + 1) + v->name;
                    }
                }
            }
            if (globalVars.count(gName)) {
                if (resultValue(globalVars[gName]->type)) {
                    if (asgn->op != "=" || !isResultExpr(asgn->value)) return fail("invalid Result assignment");
                    emitExpr(asgn->value, "t0", out, varOffsets, depth);
                    out << "    la t1, " << gName << "\n";
                    copyResult(out,"t0",0,"t1");
                    out << "    addi " << targetReg << ", t1, 0\n";
                    return;
                }
                bool isFloatVar = globalVars[gName]->type.isFloat();
                if (isFloatVar) {
                    if (isFloatExpr(asgn->value)) {
                        emitExpr(asgn->value, "ft0", out, varOffsets, depth);
                    } else {
                        emitExpr(asgn->value, "t0", out, varOffsets, depth);
                        out << "    fcvt.s.w ft0, t0\n";
                    }
                    out << "    la t1, " << gName << "\n";
                    out << "    fsw ft0, 0(t1)\n";
                    if (targetReg != "ft0" && targetReg[0] == 'f') {
                        out << "    fsgnj.s " << targetReg << ", ft0, ft0\n";
                    }
                    return;
                }
                emitExpr(asgn->value, "t0", out, varOffsets, depth);
                out << "    la t1, " << gName << "\n";
                emitCompound(out, asgn->op, 0, "t1");
                out << "    sw t0, 0(t1)\n";
                if (targetReg != "t0") {
                    out << "    addi " << targetReg << ", t0, 0\n";
                }
                return;
            }

            int off = varOffsets[v->name];
            auto vtIt = currentVarTypes.find(v->name);
            bool isTargetFloat = (vtIt != currentVarTypes.end() && vtIt->second.isFloat());
            if (isTargetFloat) {
                if (isFloatExpr(asgn->value)) {
                    emitExpr(asgn->value, "ft0", out, varOffsets, depth);
                } else {
                    emitExpr(asgn->value, "t0", out, varOffsets, depth);
                    out << "    fcvt.s.w ft0, t0\n";
                }
                if (asgn->op == "+=") {
                    out << "    flw ft1, " << off << "(sp)\n";
                    out << "    fadd.s ft0, ft1, ft0\n";
                } else if (asgn->op == "-=") {
                    out << "    flw ft1, " << off << "(sp)\n";
                    out << "    fsub.s ft0, ft1, ft0\n";
                } else if (asgn->op == "*=") {
                    out << "    flw ft1, " << off << "(sp)\n";
                    out << "    fmul.s ft0, ft1, ft0\n";
                } else if (asgn->op == "/=") {
                    out << "    flw ft1, " << off << "(sp)\n";
                    out << "    fdiv.s ft0, ft1, ft0\n";
                }
                out << "    fsw ft0, " << off << "(sp)\n";
                if (targetReg != "ft0" && targetReg[0] == 'f') {
                    out << "    fsgnj.s " << targetReg << ", ft0, ft0\n";
                }
                return;
            }

            emitExpr(asgn->value, "t0", out, varOffsets, depth);
            emitCompound(out, asgn->op, off, "sp");
            out << "    sw t0, " << off << "(sp)\n";
            if (targetReg != "t0") {
                out << "    addi " << targetReg << ", t0, 0\n";
            }
        } else if (auto mem = ast_cast<MemberExpr>(asgn->target)) {
            int scratchOffset = depth * 4;
            emitExpr(asgn->value, "t0", out, varOffsets, depth);
            out << "    sw t0, " << scratchOffset << "(sp)\n";

            if (mem->isArrow) {
                emitExpr(mem->target, "t1", out, varOffsets, depth + 1);
                int mOffset = 0;
                if (auto targetVar = ast_cast<VarExpr>(mem->target)) {
                    if (targetVar->name == "this") {
                        auto sit = structs.find(currentClass);
                        if (sit != structs.end()) {
                            auto fit = sit->second.fields.find(mem->member);
                            if (fit != sit->second.fields.end()) mOffset = fit->second.offset;
                        }
                    } else {
                        std::string resolvedTargetClass;
                        auto vtIt = currentVarTypes.find(targetVar->name);
                        if (vtIt != currentVarTypes.end()) {
                            resolvedTargetClass = resolveClassName(vtIt->second.name);
                        } else if (!currentClass.empty() && structs.count(currentClass) && structs[currentClass].fields.count(targetVar->name)) {
                            resolvedTargetClass = resolveClassName(structs[currentClass].fields[targetVar->name].type.name);
                        } else if (globalVars.count(targetVar->name)) {
                            resolvedTargetClass = resolveClassName(globalVars[targetVar->name]->type.name);
                        }
                        if (!resolvedTargetClass.empty()) {
                            auto sit = structs.find(resolvedTargetClass);
                            if (sit != structs.end()) {
                                auto fit = sit->second.fields.find(mem->member);
                                if (fit != sit->second.fields.end()) mOffset = fit->second.offset;
                            }
                        }
                    }
                }
                out << "    lw t0, " << scratchOffset << "(sp)\n";
                emitCompound(out, asgn->op, mOffset, "t1");
                out << "    sw t0, " << mOffset << "(t1)\n";
            } else {
                if (auto targetVar = ast_cast<VarExpr>(mem->target)) {
                    if (targetVar->name == "this") {
                        auto sit = structs.find(currentClass);
                        int mOffset = 0;
                        if (sit != structs.end()) {
                            auto fit = sit->second.fields.find(mem->member);
                            if (fit != sit->second.fields.end()) mOffset = fit->second.offset;
                        }
                        out << "    lw t1, " << varOffsets["this"] << "(sp)\n";
                        out << "    lw t0, " << scratchOffset << "(sp)\n";
                        emitCompound(out, asgn->op, mOffset, "t1");
                        out << "    sw t0, " << mOffset << "(t1)\n";
                    } else {
                        auto vtIt = currentVarTypes.find(targetVar->name);
                        int mOffset = 0;
                        if (vtIt != currentVarTypes.end()) {
                            auto sit = structs.find(resolveClassName(vtIt->second.name));
                            if (sit != structs.end()) {
                                auto fit = sit->second.fields.find(mem->member);
                                if (fit != sit->second.fields.end()) mOffset = fit->second.offset;
                            }
                        }
                        int totalOff = varOffsets[targetVar->name] + mOffset;
                        out << "    lw t0, " << scratchOffset << "(sp)\n";
                        emitCompound(out, asgn->op, totalOff, "sp");
                        out << "    sw t0, " << totalOff << "(sp)\n";
                    }
                }
            }
            if (targetReg != "t0") {
                out << "    addi " << targetReg << ", t0, 0\n";
            }
        } else if (auto idx = ast_cast<IndexExpr>(asgn->target)) {
            int scratchVal = depth * 4;
            int scratchTarget = (depth + 1) * 4;

            emitExpr(asgn->value, "t0", out, varOffsets, depth);
            out << "    sw t0, " << scratchVal << "(sp)\n";

            int esize = 4;
            if (auto targetVar = ast_cast<VarExpr>(idx->target)) {
                auto vtIt = currentVarTypes.find(targetVar->name);
                if (vtIt != currentVarTypes.end()) {
                    esize = getElemSize(vtIt->second);
                    if ((vtIt->second.kind == TypeKind::Custom && !vtIt->second.isPointer()) || vtIt->second.isArray()) {
                        int off = varOffsets[targetVar->name];
                        out << "    addi t1, sp, " << off << "\n";
                    } else {
                        emitExpr(idx->target, "t1", out, varOffsets, depth + 1);
                    }
                } else if (!currentClass.empty()) {
                    auto sit = structs.find(currentClass);
                    if (sit != structs.end()) {
                        auto fit = sit->second.fields.find(targetVar->name);
                        if (fit != sit->second.fields.end()) {
                            esize = getElemSize(fit->second.type);
                        }
                    }
                    emitExpr(idx->target, "t1", out, varOffsets, depth + 1);
                } else if (globalVars.count(targetVar->name)) {
                    esize = getElemSize(globalVars[targetVar->name]->type);
                    emitExpr(idx->target, "t1", out, varOffsets, depth + 1);
                } else {
                    emitExpr(idx->target, "t1", out, varOffsets, depth + 1);
                }
            } else if (auto mem = ast_cast<MemberExpr>(idx->target)) {
                if (auto targetVar = ast_cast<VarExpr>(mem->target)) {
                    std::string cls;
                    if (targetVar->name == "this") {
                        cls = currentClass;
                    } else {
                        auto vtIt = currentVarTypes.find(targetVar->name);
                        if (vtIt != currentVarTypes.end()) cls = resolveClassName(vtIt->second.name);
                    }
                    if (!cls.empty()) {
                        auto sit = structs.find(cls);
                        if (sit != structs.end()) {
                            auto fit = sit->second.fields.find(mem->member);
                            if (fit != sit->second.fields.end()) {
                                esize = getElemSize(fit->second.type);
                            }
                        }
                    }
                }
                emitExpr(idx->target, "t1", out, varOffsets, depth + 1);
            } else {
                emitExpr(idx->target, "t1", out, varOffsets, depth + 1);
            }
            out << "    sw t1, " << scratchTarget << "(sp)\n";

            emitExpr(idx->index, "t2", out, varOffsets, depth + 2);
            out << "    lw t1, " << scratchTarget << "(sp)\n";
            out << "    lw t0, " << scratchVal << "(sp)\n";

            if (esize == 1) {
                out << "    add t1, t1, t2\n";
                emitCompound(out, asgn->op, 0, "t1", 1);
                out << "    sb t0, 0(t1)\n";
            } else if (esize == 2) {
                out << "    slli t2, t2, 1\n";
                out << "    add t1, t1, t2\n";
                emitCompound(out, asgn->op, 0, "t1", 2);
                out << "    sh t0, 0(t1)\n";
            } else {
                out << "    slli t2, t2, 2\n";
                out << "    add t1, t1, t2\n";
                emitCompound(out, asgn->op, 0, "t1", 4);
                out << "    sw t0, 0(t1)\n";
            }
            if (targetReg != "t0") {
                out << "    addi " << targetReg << ", t0, 0\n";
            }
        } else if (auto u = ast_cast<UnaryExpr>(asgn->target)) {
            if (u->op == "*") {
                int scratchOffset = depth * 4;
                emitExpr(asgn->value, "t0", out, varOffsets, depth);
                out << "    sw t0, " << scratchOffset << "(sp)\n";
                emitExpr(u->operand, "t1", out, varOffsets, depth + 1);
                out << "    lw t0, " << scratchOffset << "(sp)\n";
                emitCompound(out, asgn->op, 0, "t1", 4);
                out << "    sw t0, 0(t1)\n";
                if (targetReg != "t0") {
                    out << "    addi " << targetReg << ", t0, 0\n";
                }
            }
        }
    } else if (auto call = ast_cast<CallExpr>(expr)) {
        if (call->callee == "Ok" || call->callee == "Err") {
            bool error = call->callee == "Err";
            if (!call->args.empty() && isResultExpr(call->args.front()))
                return fail("nested Result payload is unsupported");
            if (call->args.size() > 1) return fail("expected a single Result payload");
            if (call->args.empty()) out << "    li t0, 0\n";
            else if (isFloatExpr(call->args[0])) {
                emitExpr(call->args[0], "ft0", out, varOffsets, depth+1);
                out << "    fmv.x.w t0, ft0\n";
            } else emitExpr(call->args[0], "t0", out, varOffsets, depth+1);
            int slot = resultSlot(depth);
            out << "    li t1, " << error << "\n";
            out << "    sw t1, " << slot << "(sp)\n";
            out << "    sw " << (error ? "zero" : "t0") << ", " << slot+4 << "(sp)\n";
            out << "    sw " << (error ? "t0" : "zero") << ", " << slot+8 << "(sp)\n";
            out << "    addi " << targetReg << ", sp, " << slot << "\n";
            return;
        }

        bool isMethodOnThis;
        std::string targetCallee = callTarget(call,isMethodOnThis);
        int intArgIdx = isMethodOnThis ? 1 : 0;
        int floatArgIdx = 0;
        auto vit = varOffsets.find(targetCallee);
        const bool cPrintf = targetCallee == "printf" && vit == varOffsets.end()
                             && !overloads.count(targetCallee);
        if (cPrintf && (call->args.empty() || call->args.size() > 8 || depth + call->args.size() >= 16))
            return fail("invalid printf argument count or depth");
        // psABI integer calling convention for variadic doubles. Word 8
        // starts the outgoing stack area, including any alignment gap.
        int words = 0;
        bool wide[8] = {};
        for (size_t i = 0; i < call->args.size() && i < 8; ++i) {
            int argSlot = (depth + 1 + i) * 4;
            wide[i] = isFloatExpr(call->args[i]);
            if (cPrintf && wide[i] && !i) return fail("invalid printf format");
            if (cPrintf) words = wide[i] ? ((words + 1) & ~1) + 2 : words + 1;
            if (wide[i]) {
                emitExpr(call->args[i], "ft0", out, varOffsets, depth + 1 + i);
                out << "    fsw ft0, " << argSlot << "(sp)\n";
            } else {
                emitExpr(call->args[i], "t0", out, varOffsets, depth + 1 + i);
                out << "    sw t0, " << argSlot << "(sp)\n";
            }
        }
        const int outgoing = words > 8 ? ((words - 8) * 4 + 15) & ~15 : 0;
        if (outgoing) out << "    addi sp, sp, -" << outgoing << "\n";
        if (isMethodOnThis) {
            out << "    lw a0, " << varOffsets["this"] << "(sp)\n";
        }
        for (size_t i = 0; i < call->args.size() && i < 8; ++i) {
            int argSlot = (depth + 1 + i) * 4;
            if (cPrintf && (wide[i] || intArgIdx >= 8)) {
                out << "    lw t0, " << argSlot + outgoing << "(sp)\n";
                if (wide[i]) {
                    needsDoublePromotion = true;
                    intArgIdx = (intArgIdx + 1) & ~1;
                    out << "    jal ra, .Lpromote\n";
                }
                for (int j = 0; j < (wide[i] ? 2 : 1); ++j, ++intArgIdx) {
                    if (intArgIdx < 8) out << "    mv a" << intArgIdx << ", t" << j << "\n";
                    else out << "    sw t" << j << ", " << (intArgIdx - 8) * 4 << "(sp)\n";
                }
            } else if (wide[i]) {
                if (floatArgIdx < 8) {
                    out << "    flw fa" << floatArgIdx++ << ", " << argSlot << "(sp)\n";
                }
            } else {
                if (intArgIdx < 8) {
                    out << "    lw a" << intArgIdx++ << ", " << argSlot + outgoing << "(sp)\n";
                }
            }
        }
        if (vit != varOffsets.end()) {
            out << "    lw t2, " << vit->second << "(sp)\n";
            out << "    jalr ra, 0(t2)\n";
        } else {
            out << "    call " << targetCallee << "\n";
        }

        if (outgoing) out << "    addi sp, sp, " << outgoing << "\n";
        bool isFloatRet = false;
        auto fit = functionReturnTypes.find(targetCallee);
        if (fit != functionReturnTypes.end() && resultValue(fit->second)) emitResultCall(depth, out);
        if (fit != functionReturnTypes.end() && fit->second.isFloat()) isFloatRet = true;

        if (isFloatRet) {
            if (targetReg[0] == 'f') {
                if (targetReg != "fa0") {
                    out << "    fsgnj.s " << targetReg << ", fa0, fa0\n";
                }
            } else {
                out << "    fcvt.w.s " << targetReg << ", fa0\n";
            }
        } else {
            if (targetReg[0] == 'f') {
                out << "    fcvt.s.w " << targetReg << ", a0\n";
            } else if (targetReg != "a0") {
                out << "    addi " << targetReg << ", a0, 0\n";
            }
        }
    } else if (auto mcall = ast_cast<MethodCallExpr>(expr)) {
        if (mcall->method == "isError" || mcall->method == "isOk" ||
            mcall->method == "value" || mcall->method == "error" ||
            mcall->method == "orElse") {
            emitExpr(mcall->object, "t0", out, varOffsets, depth);
            if (mcall->method == "isError") {
                out << "    lw " << targetReg << ", 0(t0)\n";
            } else if (mcall->method == "isOk") {
                out << "    lw t1, 0(t0)\n";
                out << "    seqz " << targetReg << ", t1\n";
            } else if (mcall->method == "value") {
                if (targetReg[0] == 'f') {
                    out << "    flw " << targetReg << ", 4(t0)\n";
                } else {
                    out << "    lw " << targetReg << ", 4(t0)\n";
                }
            } else if (mcall->method == "error") {
                out << "    lw " << targetReg << ", 8(t0)\n";
            } else if (mcall->method == "orElse") {
                int resSlot = depth * 4;
                out << "    sw t0, " << resSlot << "(sp)\n";
                std::string lblElse = newLabel("orelse_def");
                std::string lblEnd = newLabel("orelse_end");
                out << "    lw t1, 0(t0)\n";
                out << "    bne t1, zero, " << lblElse << "\n";
                if (targetReg[0] == 'f') {
                    out << "    flw " << targetReg << ", 4(t0)\n";
                } else {
                    out << "    lw " << targetReg << ", 4(t0)\n";
                }
                out << "    j " << lblEnd << "\n";
                out << lblElse << ":\n";
                if (!mcall->args.empty()) {
                    emitExpr(mcall->args[0], targetReg, out, varOffsets, depth + 1);
                } else {
                    out << "    li " << targetReg << ", 0\n";
                }
                out << lblEnd << ":\n";
            }
            return;
        }

        // Check if object is a namespace
        if (auto targetVar = ast_cast<VarExpr>(mcall->object)) {
            if (namespaces.count(targetVar->name)) {
                std::string mangledName = selectOverload(targetVar->name + "_" + mcall->method, mcall->args);
                int intArgIdx = 0;
                int floatArgIdx = 0;
                for (size_t i = 0; i < mcall->args.size() && i < 8; ++i) {
                    int argSlot = (depth + i) * 4;
                    if (isFloatExpr(mcall->args[i])) {
                        emitExpr(mcall->args[i], "ft0", out, varOffsets, depth + i);
                        out << "    fsw ft0, " << argSlot << "(sp)\n";
                    } else {
                        emitExpr(mcall->args[i], "t0", out, varOffsets, depth + i);
                        out << "    sw t0, " << argSlot << "(sp)\n";
                    }
                }
                for (size_t i = 0; i < mcall->args.size() && i < 8; ++i) {
                    int argSlot = (depth + i) * 4;
                    if (isFloatExpr(mcall->args[i])) {
                        if (floatArgIdx < 8) {
                            out << "    flw fa" << floatArgIdx++ << ", " << argSlot << "(sp)\n";
                        }
                    } else {
                        if (intArgIdx < 8) {
                            out << "    lw a" << intArgIdx++ << ", " << argSlot << "(sp)\n";
                        }
                    }
                }
                out << "    call " << mangledName << "\n";

                bool isFloatRet = false;
                auto fit = functionReturnTypes.find(mangledName);
                if (fit != functionReturnTypes.end() && resultValue(fit->second)) emitResultCall(depth, out);
                if (fit != functionReturnTypes.end() && fit->second.isFloat()) isFloatRet = true;

                if (isFloatRet) {
                    if (targetReg[0] == 'f') {
                        if (targetReg != "fa0") {
                            out << "    fsgnj.s " << targetReg << ", fa0, fa0\n";
                        }
                    } else {
                        out << "    fcvt.w.s " << targetReg << ", fa0\n";
                    }
                } else {
                    if (targetReg[0] == 'f') {
                        out << "    fcvt.s.w " << targetReg << ", a0\n";
                    } else if (targetReg != "a0") {
                        out << "    addi " << targetReg << ", a0, 0\n";
                    }
                }
                return;
            }
        }

        // 1. Determine target class name
        std::string className;
        bool isPointerObj = false;
        std::string resolvedGlobalObj;
        if (auto targetVar = ast_cast<VarExpr>(mcall->object)) {
            if (targetVar->name == "this") {
                className = currentClass;
                isPointerObj = true;
            } else {
                auto vtIt = currentVarTypes.find(targetVar->name);
                if (vtIt != currentVarTypes.end()) {
                    className = vtIt->second.name;
                    isPointerObj = vtIt->second.isPointer();
                } else if (!currentClass.empty() && structs.count(currentClass) && structs[currentClass].fields.count(targetVar->name)) {
                    className = structs[currentClass].fields[targetVar->name].type.name;
                    isPointerObj = structs[currentClass].fields[targetVar->name].type.isPointer();
                } else {
                    std::string gName = targetVar->name;
                    if (!globalVars.count(gName) && !currentFunc.empty()) {
                        size_t us = currentFunc.rfind('_');
                        if (us != std::string::npos && globalVars.count(currentFunc.substr(0, us + 1) + targetVar->name)) {
                            gName = currentFunc.substr(0, us + 1) + targetVar->name;
                        } else {
                            size_t fs = currentFunc.find('_');
                            if (fs != std::string::npos && globalVars.count(currentFunc.substr(0, fs + 1) + targetVar->name)) {
                                gName = currentFunc.substr(0, fs + 1) + targetVar->name;
                            }
                        }
                    }
                    if (globalVars.count(gName)) {
                        resolvedGlobalObj = gName;
                        className = globalVars[gName]->type.name;
                        isPointerObj = globalVars[gName]->type.isPointer();
                    }
                }
            }
        }
        if (className.empty()) {
            className = currentClass; // fallback
        }
        className = resolveClassName(className);

        // 2. Evaluate object address and store in scratch slot (depth * 4)
        int objSlot = depth * 4;
        if (auto targetVar = ast_cast<VarExpr>(mcall->object)) {
            if (targetVar->name == "this") {
                out << "    lw t0, " << varOffsets["this"] << "(sp)\n";
            } else if (!resolvedGlobalObj.empty()) {
                out << "    la t1, " << resolvedGlobalObj << "\n";
                out << "    lw t0, 0(t1)\n";
            } else if (!currentClass.empty() && !varOffsets.count(targetVar->name) && structs.count(currentClass) && structs[currentClass].fields.count(targetVar->name)) {
                int fOff = structs[currentClass].fields[targetVar->name].offset;
                out << "    lw t1, " << varOffsets["this"] << "(sp)\n";
                out << "    lw t0, " << fOff << "(t1)\n";
            } else if (isPointerObj) {
                out << "    lw t0, " << varOffsets[targetVar->name] << "(sp)\n";
            } else {
                // Stack object: pass address &obj
                out << "    addi t0, sp, " << varOffsets[targetVar->name] << "\n";
            }
        } else {
            emitExpr(mcall->object, "t0", out, varOffsets, depth);
        }
        out << "    sw t0, " << objSlot << "(sp)\n";

        // 3. Evaluate arguments into scratch slots (depth + 1 + i) * 4
        for (size_t i = 0; i < mcall->args.size() && i < 7; ++i) {
            int argSlot = (depth + 1 + i) * 4;
            if (isFloatExpr(mcall->args[i])) {
                emitExpr(mcall->args[i], "ft0", out, varOffsets, depth + 1 + i);
                out << "    fsw ft0, " << argSlot << "(sp)\n";
            } else {
                emitExpr(mcall->args[i], "t0", out, varOffsets, depth + 1 + i);
                out << "    sw t0, " << argSlot << "(sp)\n";
            }
        }

        // 4. Load object address into a0
        out << "    lw a0, " << objSlot << "(sp)\n";

        // 5. Load arguments into a1..a7 / fa0..fa7
        int intArgIdx = 1; // start at a1
        int floatArgIdx = 0;
        for (size_t i = 0; i < mcall->args.size() && i < 7; ++i) {
            int argSlot = (depth + 1 + i) * 4;
            if (isFloatExpr(mcall->args[i])) {
                if (floatArgIdx < 8) {
                    out << "    flw fa" << floatArgIdx++ << ", " << argSlot << "(sp)\n";
                }
            } else {
                if (intArgIdx < 8) {
                    out << "    lw a" << intArgIdx++ << ", " << argSlot << "(sp)\n";
                }
            }
        }

        // 6. Call ClassName_methodName
        std::string mangledName = className + "_" + mcall->method;
        out << "    call " << mangledName << "\n";

        // 7. Handle return value
        bool isFloatRet = false;
        auto fit = functionReturnTypes.find(mangledName);
        if (fit != functionReturnTypes.end() && resultValue(fit->second)) emitResultCall(depth, out);
        if (fit != functionReturnTypes.end() && fit->second.isFloat()) isFloatRet = true;

        if (isFloatRet) {
            if (targetReg[0] == 'f') {
                if (targetReg != "fa0") {
                    out << "    fsgnj.s " << targetReg << ", fa0, fa0\n";
                }
            } else {
                out << "    fcvt.w.s " << targetReg << ", fa0\n";
            }
        } else {
            if (targetReg[0] == 'f') {
                out << "    fcvt.s.w " << targetReg << ", a0\n";
            } else if (targetReg != "a0") {
                out << "    addi " << targetReg << ", a0, 0\n";
            }
        }
    } else if (auto sz = ast_cast<SizeofExpr>(expr)) {
        int s = getTypeSize(sz->targetType);
        if (s <= 0) s = 4;
        if (targetReg[0] == 'f') {
            out << "    li t0, " << s << "\n";
            out << "    fcvt.s.w " << targetReg << ", t0\n";
        } else {
            out << "    li " << targetReg << ", " << s << "\n";
        }
    } else if (auto del = ast_cast<DeleteExpr>(expr)) {
        emitExpr(del->target, "a0", out, varOffsets, depth);
        // Earlier source explicitly deleted heap-allocated Result wrappers.
        if (!isResultExpr(del->target)) out << "    call free\n";
        if (targetReg != "a0") {
            out << "    addi " << targetReg << ", zero, 0\n";
        }
    } else if (auto nexpr = ast_cast<NewExpr>(expr)) {
        // 1. Get class size
        int clsSize = 4;
        std::string clsName = resolveClassName(nexpr->className);
        auto sit = structs.find(clsName);
        if (sit != structs.end()) {
            clsSize = sit->second.totalSize;
        }
        if (clsSize <= 0) clsSize = 4;

        // 2. Evaluate constructor arguments and store in scratch slots (depth + 1 + i) * 4
        for (size_t i = 0; i < nexpr->args.size() && i < 7; ++i) {
            int argSlot = (depth + 1 + i) * 4;
            if (isFloatExpr(nexpr->args[i])) {
                emitExpr(nexpr->args[i], "ft0", out, varOffsets, depth + 1 + i);
                out << "    fsw ft0, " << argSlot << "(sp)\n";
            } else {
                emitExpr(nexpr->args[i], "t0", out, varOffsets, depth + 1 + i);
                out << "    sw t0, " << argSlot << "(sp)\n";
            }
        }

        // 3. Allocate heap memory: a0 = clsSize; call malloc
        out << "    li a0, " << clsSize << "\n";
        out << "    call malloc\n";

        // 4. Save allocated pointer in scratch slot depth * 4
        int ptrSlot = depth * 4;
        out << "    sw a0, " << ptrSlot << "(sp)\n";

        // 5. Load constructor arguments into a1..a7 / fa0..fa7
        int intArgIdx = 1; // starts at a1
        int floatArgIdx = 0;
        for (size_t i = 0; i < nexpr->args.size() && i < 7; ++i) {
            int argSlot = (depth + 1 + i) * 4;
            if (isFloatExpr(nexpr->args[i])) {
                if (floatArgIdx < 8) {
                    out << "    flw fa" << floatArgIdx++ << ", " << argSlot << "(sp)\n";
                }
            } else {
                if (intArgIdx < 8) {
                    out << "    lw a" << intArgIdx++ << ", " << argSlot << "(sp)\n";
                }
            }
        }

        // 6. Reload allocated pointer to a0
        out << "    lw a0, " << ptrSlot << "(sp)\n";

        // 7. Call constructor ClassName_ClassName
        std::string ctorName = clsName + "_" + clsName;
        out << "    call " << ctorName << "\n";

        // 8. Result is the allocated pointer (saved in ptrSlot)
        out << "    lw " << targetReg << ", " << ptrSlot << "(sp)\n";
    } else if (auto tryExp = ast_cast<TryExpr>(expr)) {
        // Evaluate the inner expression (produces a Result*) into t0
        emitExpr(tryExp->expr, "t0", out, varOffsets, depth);
        // Result layout:
        // offset 0: is_err (i32)
        // offset 4: val (i32)
        // offset 8: err (i32)
        std::string lblOk = newLabel("try_ok");
        out << "    lw t1, 0(t0)\n";
        out << "    beq t1, zero, " << lblOk << "\n";
        if (resultValue(currentFuncReturnType)) {
            out << "    addi a0, t0, 0\n";
            emitResultReturn(out, varOffsets);
        } else {
            // A scalar entry point returns the error code, never a frame address.
            out << "    lw a0, 8(t0)\n";
            if (!currentDefers.empty()) {
                out << "    sw a0, " << varOffsets.at(".return") << "(sp)\n";
                emitCleanup(0, out, varOffsets);
                out << "    lw a0, " << varOffsets.at(".return") << "(sp)\n";
            }
            out << "    jal zero, .Lret_" << currentFunc << "\n";
        }
        out << lblOk << ":\n";
        // Success: extract the unwrapped value from 4(t0) into targetReg
        if (targetReg[0] == 'f') {
            out << "    flw " << targetReg << ", 4(t0)\n";
        } else {
            out << "    lw " << targetReg << ", 4(t0)\n";
        }
    }
}

} // namespace maiascript
