// Decompile every function of an imported program.
// Headless: -postScript DecompileAll.java
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.util.task.ConsoleTaskMonitor;

public class DecompileAll extends GhidraScript {
    public void run() throws Exception {
        DecompInterface ifc = new DecompInterface();
        ifc.toggleCCode(true);
        ifc.toggleSyntaxTree(true);
        ifc.openProgram(currentProgram);
        ConsoleTaskMonitor mon = new ConsoleTaskMonitor();
        FunctionManager fm = currentProgram.getFunctionManager();
        for (Function f : fm.getFunctions(true)) {
            DecompileResults r = ifc.decompileFunction(f, 120, mon);
            println("// ==== " + f.getName() + " @ " + f.getEntryPoint());
            if (r != null && r.decompileCompleted() && r.getDecompiledFunction() != null)
                println(r.getDecompiledFunction().getC());
            else
                println("// DECOMP FAILED: " + (r == null ? "null" : r.getErrorMessage()));
            println("");
        }
        ifc.dispose();
    }
}
