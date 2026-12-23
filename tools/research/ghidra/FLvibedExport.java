// Dumps one program of the Ghidra project to plain text, so agents read the map with grep, in parallel, without the
// project lock or the server (the lead, 5 Dec 2026: bulk work off live Ghidra). Writes <out>\<program>\:
//   functions.tsv  entry, name (namespace-qualified), name source, signature, signature source, calling convention,
//                  body bytes, thunk, tags
//   refs.tsv       from (instruction), from function entry, to, to function entry or "", reference type: every reference
//                  out of a function body except jumps inside the same function
//   strings.tsv    address, length, the string (tabs and line breaks escaped)
//   labels.tsv     address, name, source: every non-default symbol that is not a function (globals, vtables, data)
//   types.tsv      category path, name, size, member count: every structure / union with members
//   summary.tsv    key, value: functions, named (source not DEFAULT), typed (signature source not DEFAULT), per source
// Read-only. Headless: analyzeHeadless <proj> FLvibed -process [<file>] -noanalysis -readOnly -postScript FLvibedExport.java <out>
// (tools\research\ghidra\ghidra.ps1 -Export). The coverage table: node gq.js cov (reads the summaries).
// @category FLvibed
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.Composite;
import ghidra.program.model.data.DataType;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.FunctionTag;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.model.symbol.Symbol;
import ghidra.program.model.symbol.SymbolIterator;
import ghidra.program.model.symbol.SymbolType;
import java.io.BufferedWriter;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.util.Iterator;
import java.util.Map;
import java.util.TreeMap;

public class FLvibedExport extends GhidraScript {
    private static String esc(String s) {
        if (s == null) return "";
        return s.replace("\\", "\\\\").replace("\t", "\\t").replace("\r", "\\r").replace("\n", "\\n");
    }

    private static String hex(Address a) {
        return "0x" + Long.toHexString(a.getOffset()).toUpperCase();
    }

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 1) throw new IllegalArgumentException("usage: FLvibedExport.java <out folder>");
        Path dir = Paths.get(args[0], currentProgram.getName());
        Files.createDirectories(dir);
        Map<String, Long> sum = new TreeMap<>();
        sum.put("image_base", currentProgram.getImageBase().getOffset());

        int total = 0, named = 0, typed = 0;
        try (BufferedWriter w = Files.newBufferedWriter(dir.resolve("functions.tsv"), StandardCharsets.UTF_8)) {
            w.write("entry\tname\tname_source\tsignature\tsignature_source\tconvention\tbytes\tthunk\ttags\n");
            FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
            while (it.hasNext()) {
                Function f = it.next();
                if (monitor.isCancelled()) break;
                total++;
                SourceType ns = f.getSymbol().getSource(), ss = f.getSignatureSource();
                if (ns != SourceType.DEFAULT) named++;
                if (ss != SourceType.DEFAULT) typed++;
                sum.merge("named_" + ns.name(), 1L, Long::sum);
                sum.merge("typed_" + ss.name(), 1L, Long::sum);
                StringBuilder tags = new StringBuilder();
                for (FunctionTag t : f.getTags()) tags.append(tags.length() > 0 ? "," : "").append(t.getName());
                for (FunctionTag t : f.getTags()) sum.merge("tag_" + t.getName(), 1L, Long::sum);
                w.write(hex(f.getEntryPoint()) + "\t" + esc(f.getName(true)) + "\t" + ns + "\t"
                        + esc(f.getPrototypeString(false, false)) + "\t" + ss + "\t" + esc(f.getCallingConventionName()) + "\t"
                        + f.getBody().getNumAddresses() + "\t" + (f.isThunk() ? 1 : 0) + "\t" + tags + "\n");
            }
        }
        sum.put("functions", (long) total);
        sum.put("named", (long) named);
        sum.put("typed", (long) typed);

        long refs = 0;
        try (BufferedWriter w = Files.newBufferedWriter(dir.resolve("refs.tsv"), StandardCharsets.UTF_8)) {
            w.write("from\tfrom_function\tto\tto_function\ttype\n");
            InstructionIterator ii = currentProgram.getListing().getInstructions(true);
            while (ii.hasNext()) {
                Instruction ins = ii.next();
                if (monitor.isCancelled()) break;
                Function from = getFunctionContaining(ins.getAddress());
                for (Reference r : ins.getReferencesFrom()) {
                    Address to = r.getToAddress();
                    if (!to.isMemoryAddress() && !to.isExternalAddress()) continue;
                    Function tf = to.isMemoryAddress() ? getFunctionContaining(to) : null;
                    if (r.getReferenceType().isJump() && from != null && from.equals(tf)) continue;
                    w.write(hex(ins.getAddress()) + "\t" + (from == null ? "" : hex(from.getEntryPoint())) + "\t"
                            + (to.isExternalAddress() ? "EXT:" + esc(String.valueOf(currentProgram.getSymbolTable().getPrimarySymbol(to))) : hex(to))
                            + "\t" + (tf == null ? "" : hex(tf.getEntryPoint())) + "\t" + r.getReferenceType() + "\n");
                    refs++;
                }
            }
        }
        sum.put("refs", refs);

        long strings = 0;
        try (BufferedWriter w = Files.newBufferedWriter(dir.resolve("strings.tsv"), StandardCharsets.UTF_8)) {
            w.write("address\tlength\tstring\n");
            DataIterator di = currentProgram.getListing().getDefinedData(true);
            while (di.hasNext()) {
                Data d = di.next();
                if (monitor.isCancelled()) break;
                if (!d.hasStringValue()) continue;
                Object v = d.getValue();
                w.write(hex(d.getAddress()) + "\t" + d.getLength() + "\t" + esc(String.valueOf(v)) + "\n");
                strings++;
            }
        }
        sum.put("strings", strings);

        long labels = 0;
        try (BufferedWriter w = Files.newBufferedWriter(dir.resolve("labels.tsv"), StandardCharsets.UTF_8)) {
            w.write("address\tname\tsource\n");
            SymbolIterator si = currentProgram.getSymbolTable().getAllSymbols(true);
            while (si.hasNext()) {
                Symbol s = si.next();
                if (s.getSource() == SourceType.DEFAULT || s.getSymbolType() != SymbolType.LABEL || s.isExternal()) continue;
                w.write(hex(s.getAddress()) + "\t" + esc(s.getName(true)) + "\t" + s.getSource() + "\n");
                labels++;
            }
        }
        sum.put("labels", labels);

        long types = 0;
        try (BufferedWriter w = Files.newBufferedWriter(dir.resolve("types.tsv"), StandardCharsets.UTF_8)) {
            w.write("category\tname\tsize\tmembers\n");
            Iterator<DataType> ti = currentProgram.getDataTypeManager().getAllDataTypes();
            while (ti.hasNext()) {
                DataType t = ti.next();
                if (!(t instanceof Composite c) || c.getNumComponents() == 0) continue;
                w.write(esc(t.getCategoryPath().getPath()) + "\t" + esc(t.getName()) + "\t" + t.getLength() + "\t" + c.getNumComponents() + "\n");
                types++;
                sum.merge(t.getCategoryPath().getPath().startsWith("/FLvibed") ? "types_flvibed" : "types_other", 1L, Long::sum);
            }
        }
        sum.put("types_with_members", types);

        try (BufferedWriter w = Files.newBufferedWriter(dir.resolve("summary.tsv"), StandardCharsets.UTF_8)) {
            for (Map.Entry<String, Long> e : sum.entrySet()) w.write(e.getKey() + "\t" + e.getValue() + "\n");
        }
        println("FLvibedExport: " + currentProgram.getName() + " " + total + " functions, " + named + " named, " + typed
                + " typed, " + refs + " refs, " + strings + " strings, " + labels + " labels, " + types + " types -> " + dir);
    }
}
