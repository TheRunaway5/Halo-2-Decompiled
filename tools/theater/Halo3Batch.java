// Offline coverage pass for the local MCC Halo 3 engine.
// @category Halo2.Theater

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.SourceType;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.security.MessageDigest;
import java.util.*;
import java.util.concurrent.*;

public class Halo3Batch extends GhidraScript {
    private final List<Function> targets = new ArrayList<>();
    private BufferedWriter receipt;
    private int completed;

    private synchronized void report(Function f, String status, int bytes, String digest) throws IOException {
        receipt.write(f.getEntryPoint() + "\t" + status + "\t" + bytes + "\t" + digest + "\n");
        if (++completed % 250 == 0) {
            receipt.flush();
            println("Processed " + completed + "/" + targets.size());
        }
    }

    private void worker(int offset) throws Exception {
        var decompiler = new DecompInterface();
        try {
            decompiler.toggleCCode(true);
            if (!decompiler.openProgram(currentProgram)) throw new IOException("Cannot open program");
            var hash = MessageDigest.getInstance("SHA-256");
            for (int i = offset; i < targets.size(); i += 2) {
                monitor.checkCancelled();
                var f = targets.get(i);
                var result = decompiler.decompileFunction(f, 8, monitor);
                var code = result.decompileCompleted() ? result.getDecompiledFunction() : null;
                if (code == null || code.getC().isBlank()) {
                    report(f, result.isTimedOut() ? "timeout" : "failed", 0, "-");
                    continue;
                }
                String source = code.getC();
                var bytes = source.getBytes(StandardCharsets.UTF_8);
                String status = "ok";
                if (source.contains("WARNING: Bad instruction") || source.contains("halt_baddata(")) {
                    status = "bad_instruction";
                } else if (source.contains("WARNING:")) {
                    status = source.replace("WARNING: Globals starting with '_'", "").contains("WARNING:")
                            ? "warning" : "globals_warning";
                }
                report(f, status, bytes.length, HexFormat.of().formatHex(hash.digest(bytes)));
            }
        } finally {
            decompiler.dispose();
        }
    }

    @Override public void run() throws Exception {
        Path root = Path.of(System.getenv("HALO2_TEST_SCRATCH"));
        var manager = currentProgram.getFunctionManager();
        var base = currentProgram.getImageBase();
        // Supply x64 unwind ranges as bounds. Ghidra's native decompiler
        // decodes the bytes directly. Skip the whole-program analysis pass.
        for (String row : Files.readAllLines(root.resolve("ranges.tsv"))) {
            monitor.checkCancelled();
            String[] fields = row.split("\t");
            var entry = base.add(Long.parseLong(fields[0], 16));
            var last = base.add(Long.parseLong(fields[1], 16) - 1);
            Function function = manager.getFunctionAt(entry);
            if (function == null) {
                try {
                    function = manager.createFunction(null, entry, new AddressSet(entry, last), SourceType.DEFAULT);
                } catch (ghidra.program.database.function.OverlappingFunctionException e) {
                    // A loader symbol may already own part of a candidate
                    // range. Keep only the entry when it is still available.
                    if (manager.getFunctionContaining(entry) != null) continue;
                    function = manager.createFunction(null, entry, new AddressSet(entry, entry), SourceType.DEFAULT);
                }
            }
            if (function != null) targets.add(function);
        }
        println("Registered " + targets.size() + " entry points");
        try (var output = Files.newBufferedWriter(root.resolve("results.tsv"))) {
            receipt = output;
            var pool = Executors.newFixedThreadPool(2);
            try {
                Future<Void> first = pool.submit(() -> { worker(0); return null; });
                Future<Void> second = pool.submit(() -> { worker(1); return null; });
                first.get();
                second.get();
            } finally {
                pool.shutdownNow();
            }
        }
        Files.writeString(root.resolve("finished"), Integer.toString(completed));
    }
}
