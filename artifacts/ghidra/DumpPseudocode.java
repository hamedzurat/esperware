// Ghidra headless post-script: writes the pseudocode of the .text functions to <outDir>/<program name>,
// except the addresses listed in <skipDir>/<program name> (main and runtime code, never compared).
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import java.io.PrintWriter;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.HashSet;

public class DumpPseudocode extends GhidraScript {
    public void run() throws Exception {
        String out = getScriptArgs()[0] + "/" + currentProgram.getName();
        var skip = new HashSet<Long>();
        for (String line : Files.readAllLines(Path.of(getScriptArgs()[1], currentProgram.getName()))) {
            skip.add(Long.parseLong(line));
        }
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        try (PrintWriter writer = new PrintWriter(out + ".part")) {
            for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
                var block = currentProgram.getMemory().getBlock(f.getEntryPoint());
                if (block == null || !block.getName().equals(".text") || f.isThunk()) continue;
                if (skip.contains(f.getEntryPoint().getOffset())) continue;
                DecompileResults r = decompiler.decompileFunction(f, 60, monitor);
                if (!r.decompileCompleted()) continue;
                writer.println("@@FUNC " + f.getEntryPoint().getOffset());
                writer.println(r.getDecompiledFunction().getC());
            }
        } finally {
            decompiler.dispose();
        }
        new java.io.File(out + ".part").renameTo(new java.io.File(out));
        println("ESPDOT");
    }
}
