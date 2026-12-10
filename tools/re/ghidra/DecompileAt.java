// Disassemble and decompile only the named symbols (no whole-program
// analysis). This is the fast path for the 4 MB kernel ELF.
//
// Headless:
//   analyzeHeadless <proj> <name> -import vmlinux.elf \
//     -processor ARM:LE:32:v6 -noanalysis \
//     -scriptPath tools/re/ghidra -postScript DecompileAt.java \
//     esw_cmd_register ethHw_Init bcmring_net_open
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import ghidra.program.model.address.*;
import ghidra.program.disassemble.Disassembler;
import ghidra.util.task.ConsoleTaskMonitor;

public class DecompileAt extends GhidraScript {
    public void run() throws Exception {
        DecompInterface ifc = new DecompInterface();
        ifc.toggleCCode(true);
        ifc.toggleSyntaxTree(true);
        ifc.openProgram(currentProgram);
        ConsoleTaskMonitor mon = new ConsoleTaskMonitor();
        SymbolTable st = currentProgram.getSymbolTable();
        for (String n : getScriptArgs()) {
            Address a = null;
            if (n.startsWith("0x"))
                a = currentProgram.getAddressFactory().getDefaultAddressSpace()
                        .getAddress(Long.parseLong(n.substring(2), 16));
            else {
                java.util.List<Symbol> syms = st.getGlobalSymbols(n);
                if (!syms.isEmpty())
                    a = syms.get(0).getAddress();
            }
            if (a == null) {
                println("// NOT FOUND: " + n);
                continue;
            }
            Function f = getFunctionAt(a);
            if (f == null) {
                AddressSet set = new AddressSet(a, a.add(0x800));
                Disassembler dis = Disassembler.getDisassembler(currentProgram, mon, null);
                dis.disassemble(a, set, true);
                f = createFunction(a, n);
            }
            println("// ==== " + n + " @ " + a);
            if (f == null) {
                println("// NO FUNCTION");
                continue;
            }
            DecompileResults r = ifc.decompileFunction(f, 120, mon);
            if (r != null && r.decompileCompleted() && r.getDecompiledFunction() != null)
                println(r.getDecompiledFunction().getC());
            else
                println("// DECOMP FAILED: " + (r == null ? "null" : r.getErrorMessage()));
            println("");
        }
        ifc.dispose();
    }
}
