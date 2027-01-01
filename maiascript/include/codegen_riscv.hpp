#ifndef MAIASCRIPT_CODEGEN_RISCV_HPP
#define MAIASCRIPT_CODEGEN_RISCV_HPP

#include <string>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "ast.hpp"

namespace maiascript {

struct CodegenOptions {
    bool rv32f = true;
    bool optimize = false;
    bool debugComments = true;
};

struct StructFieldInfo {
    std::string name;
    Type type;
    int offset;
};

struct StructInfo {
    std::string name;
    int totalSize;
    std::unordered_map<std::string, StructFieldInfo> fields;
};

class CodegenRISCV {
public:
    explicit CodegenRISCV(const CodegenOptions& opts = CodegenOptions());
    // Empty output indicates a diagnostic. Reusing the generator clears it.
    const std::string& error() const { return diagnostic; }
    std::string generateAssembly(const std::shared_ptr<Program>& program);

private:
    std::string diagnostic;
    void fail(const std::string& message) {
        if (diagnostic.empty()) diagnostic = message;
    }
    CodegenOptions options;
    bool needsDoublePromotion = false;
    int labelCounter;
    int currentFrameSize;
    int resultBase = 0, resultEnd = 0;
    int resultSlot(int depth);
    void emitResultCall(int depth, std::stringstream& out);
    void emitResultReturn(std::stringstream& out, std::unordered_map<std::string, int>& offsets);
    void emitFrame(const std::vector<ParamDecl>& params, const std::shared_ptr<BlockStmt>& block,
                   bool constructor, std::stringstream& out);
    void emitBody(const std::shared_ptr<BlockStmt>& block, int base,
                  std::stringstream& code, std::unordered_map<std::string, int>& offsets);
    std::string callTarget(const std::shared_ptr<CallExpr>& call, bool& isMethodOnThis);
    bool isResultExpr(const std::shared_ptr<Expr>& expr);
    std::string currentFunc;
    std::string currentClass;

    std::vector<std::string> stringLiterals;
    std::unordered_map<std::string, std::string> stringLabels;
    std::unordered_map<std::string, StructInfo> structs;
    std::unordered_map<std::string, std::shared_ptr<ClassDecl>> classes;
    std::unordered_map<std::string, std::shared_ptr<GlobalVarDecl>> globalVars;
    std::unordered_set<std::string> namespaces;
    std::unordered_map<std::string, Type> currentVarTypes;
    std::unordered_map<std::string, Type> functionReturnTypes;
    struct Overload {
        std::string symbol;
        std::vector<ParamDecl> params;
    };
    std::unordered_map<std::string, std::vector<Overload>> overloads;
    std::string selectOverload(const std::string& name,
                               const std::vector<std::shared_ptr<Expr>>& args);
    Type currentFuncReturnType;
    std::vector<std::shared_ptr<Stmt>> currentDefers;
    struct JumpScope {
        std::string exit, next;
        size_t deferBase;
    };
    std::vector<JumpScope> jumps;
    std::unordered_map<const ForeachStmt*, std::string> iterators;
    std::unordered_map<std::string, int> arrayLengths;
    void emitCleanup(size_t base, std::stringstream& out,
                     std::unordered_map<std::string, int>& varOffsets);
    void emitTruth(const std::shared_ptr<Expr>& expr, std::stringstream& out,
                   std::unordered_map<std::string, int>& varOffsets, int depth);

    std::string getOrCreateString(const std::string& str);
    std::string resolveClassName(const std::string& name) const;
    int getTypeSize(const Type& t);
    int getElemSize(const Type& t);
    bool isFloatExpr(const std::shared_ptr<Expr>& expr);

    std::string newLabel(const std::string& prefix = "L");
    void emitFunction(const std::shared_ptr<FunctionDecl>& fn, std::stringstream& out);
    void emitMethod(const std::shared_ptr<ClassDecl>& c, const std::shared_ptr<MethodDecl>& m, std::stringstream& out);
    void emitStmt(const std::shared_ptr<Stmt>& stmt, std::stringstream& out,
                  std::unordered_map<std::string, int>& varOffsets);
    void emitExpr(const std::shared_ptr<Expr>& expr, const std::string& targetReg,
                  std::stringstream& out, std::unordered_map<std::string, int>& varOffsets,
                  int depth = 0);

    void scanLocals(const std::shared_ptr<Stmt>& stmt, std::vector<std::pair<std::string, Type>>& locals);
    std::string optimizeAssembly(std::string input);
};

} // namespace maiascript

#endif // MAIASCRIPT_CODEGEN_RISCV_HPP
