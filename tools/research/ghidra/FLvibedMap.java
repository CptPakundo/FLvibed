// Applies the map's tables (research\ghidra\map\: decomp.tsv from map_decomp.js, haydn.tsv / liberty.tsv from map_ext.js,
// layouts.tsv from map_layouts.js) to one program of the project. In order:
//  1. the anchor test, per source: its rows must land on this binary's function entries (at least half of them, and at
//     most 15 % inside a function), else the source is not this build and is skipped (logged);
//  2. gaps: a function at every row address (haydn's function list, Decomp's and Liberty's names) that has none, when the
//     address is in an executable block, outside every function and defined data, not padding, and disassembles;
//  3. names, only where the function still has Ghidra's default name (a flexe.h / docs\game / export name always wins):
//     a mangled name (haydn, liberty) through the demangler, which also gives the prototype; else Decomp's name, its class
//     part as the namespace. Addresses Decomp gives two names are skipped. A Decomp method (not "static") of a function
//     whose only parameter is ECX (Ghidra's __fastcall guess) becomes __thiscall in its class, so `this` is typed;
//  4. layouts: Decomp's retail-offset structs (bases flattened in), as the class's own structure when the program has that
//     class, else under /FLvibed/decomp; a structure Ghidra or a person filled is left alone (logged).
// Every applied name gets the function tag MAP_<SOURCE> and a "map: <source> <where>" line in its plate comment (other
// plate lines are kept). Disagreements (a table name beside a different existing name) and everything skipped go to
// <log folder>\<program>.map.tsv. Prints the counts.
// Headless: analyzeHeadless <proj> FLvibed -process [<file>] -noanalysis -postScript FLvibedMap.java <map folder> <log folder>
// (tools\research\ghidra\ghidra.ps1 -Map).
// @category FLvibed
import ghidra.app.cmd.label.DemanglerCmd;
import ghidra.app.script.GhidraScript;
import ghidra.app.util.NamespaceUtils;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.Namespace;
import ghidra.program.model.symbol.SourceType;
import java.io.BufferedWriter;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.util.*;

public class FLvibedMap extends GhidraScript {
    static class Row {
        long va;
        String name, source, kind, where, note;
    }

    static class Member {
        long off;
        String type, name, count, where;
    }

    static class Layout {
        String name, base, where, mod;
        long size = -1;
        List<Member> members = new ArrayList<>();
    }

    private BufferedWriter log;
    private final Map<String, Integer> counts = new TreeMap<>();

    private void count(String k) {
        counts.merge(k, 1, Integer::sum);
    }

    private void log(String what, long va, String a, String b, String c) throws Exception {
        log.write(what + "\t0x" + Long.toHexString(va).toUpperCase() + "\t" + a + "\t" + b + "\t" + c + "\n");
    }

    private List<String[]> readTsv(Path p) throws Exception {
        List<String[]> out = new ArrayList<>();
        if (!Files.exists(p)) return out;
        List<String> lines = Files.readAllLines(p, StandardCharsets.UTF_8);
        for (int i = 1; i < lines.size(); i++)
            if (!lines.get(i).isBlank()) out.add(lines.get(i).split("\t", -1));
        return out;
    }

    // the last name component, case and underscores ignored; a mangled name is demangled first (??4X -> operator=)
    private static String fold(String n) {
        String last = n;
        if (n.startsWith("?")) {
            try {
                ghidra.app.util.demangler.DemangledObject d = ghidra.app.util.demangler.DemanglerUtil.demangle(n);
                if (d != null) last = d.getName();
            } catch (Exception e) {
                // keep the mangled text
            }
        } else {
            int k = n.lastIndexOf("::");
            last = k >= 0 ? n.substring(k + 2) : n;
        }
        return last.replaceAll("<.*$", "").replaceAll("[_~]", "").toLowerCase();
    }

    private void setMapPlate(Address a, String line) {
        String plate = getPlateComment(a);
        StringBuilder keep = new StringBuilder();
        if (plate != null)
            for (String l : plate.split("\n"))
                if (!l.startsWith("map: ")) keep.append(keep.length() > 0 ? "\n" : "").append(l);
        setPlateComment(a, (keep.length() > 0 ? keep + "\n" : "") + line);
    }

    private boolean padding(Address a) {
        try {
            byte b = getByte(a);
            return b == (byte) 0xCC || b == (byte) 0x00 || (b == (byte) 0x90 && getByte(a.add(1)) == (byte) 0x90);
        } catch (Exception e) {
            return true;
        }
    }

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 2) throw new IllegalArgumentException("usage: FLvibedMap.java <map folder> <log folder>");
        String prog = currentProgram.getName();
        if (prog.equals("FLSharp.dll") || prog.equals("HudStatus.dll") || prog.equals("HudWeaponGroups.dll")) {
            println("FLvibedMap: " + prog + " skipped (a plug-in: no retail source covers it)");
            return;
        }
        Path dir = Paths.get(args[0]);
        Files.createDirectories(Paths.get(args[1]));
        log = Files.newBufferedWriter(Paths.get(args[1], prog + ".map.tsv"), StandardCharsets.UTF_8);
        log.write("what\taddress\tproject\ttable\tdetail\n");
        try {
            apply(dir, prog);
        } finally {
            log.close();
        }
        StringBuilder s = new StringBuilder();
        for (Map.Entry<String, Integer> e : counts.entrySet()) s.append(" ").append(e.getKey()).append("=").append(e.getValue());
        println("FLvibedMap: " + prog + s);
    }

    private void apply(Path dir, String prog) throws Exception {
        // the rows of this program, by source
        Map<String, List<Row>> bySource = new LinkedHashMap<>();
        for (String f : new String[] {"liberty.tsv", "haydn.tsv", "decomp.tsv"})
            for (String[] c : readTsv(dir.resolve(f))) {
                if (!c[0].equals(prog)) continue;
                Row r = new Row();
                r.va = Long.decode(c[1]);
                r.name = c[2];
                r.source = c[3];
                r.kind = c[4];
                r.where = c[5];
                r.note = c.length > 6 ? c[6] : "";
                bySource.computeIfAbsent(r.source, k -> new ArrayList<>()).add(r);
            }

        // 1. anchors
        Set<String> anchored = new LinkedHashSet<>();
        for (Map.Entry<String, List<Row>> e : bySource.entrySet()) {
            int entry = 0, inside = 0, n = 0;
            Set<Long> seen = new HashSet<>();
            for (Row r : e.getValue()) {
                if (!seen.add(r.va)) continue;
                n++;
                Address a = toAddr(r.va);
                if (getFunctionAt(a) != null) entry++;
                else if (getFunctionContaining(a) != null) inside++;
            }
            boolean ok = n > 0 && entry * 2 >= n && inside * 100 <= 15 * (entry + inside);
            log("anchor", 0, e.getKey(), ok ? "applied" : "SKIPPED", n + " addresses, " + entry + " at entry, " + inside + " inside");
            if (ok) anchored.add(e.getKey());
            else count("skipped_source_" + e.getKey());
        }

        // 2. gaps
        TreeMap<Long, String> want = new TreeMap<>();
        for (String src : anchored)
            for (Row r : bySource.get(src))
                if (!r.note.equals("ambiguous")) want.putIfAbsent(r.va, src);
        int made = 0;
        for (Map.Entry<Long, String> e : want.entrySet()) {
            if (monitor.isCancelled()) break;
            Address a = toAddr(e.getKey());
            if (getFunctionContaining(a) != null) continue;
            MemoryBlock b = currentProgram.getMemory().getBlock(a);
            if (b == null || !b.isExecute() || !b.isInitialized()) { count("gap_not_code_" + e.getValue()); log("gap: not in code", e.getKey(), "", e.getValue(), ""); continue; }
            if (getDataContaining(a) != null) { count("gap_data_" + e.getValue()); log("gap: defined data", e.getKey(), "", e.getValue(), ""); continue; }
            if (padding(a)) { count("gap_padding_" + e.getValue()); log("gap: padding", e.getKey(), "", e.getValue(), ""); continue; }
            if (getInstructionAt(a) == null && !disassemble(a)) { count("gap_no_disasm_" + e.getValue()); log("gap: does not disassemble", e.getKey(), "", e.getValue(), ""); continue; }
            Function f = createFunction(a, null);
            if (f == null) { count("gap_failed_" + e.getValue()); log("gap: create failed", e.getKey(), "", e.getValue(), ""); continue; }
            f.addTag("MAP_GAP_" + e.getValue().toUpperCase());
            count("gap_created_" + e.getValue());
            made++;
        }
        if (made > 0) analyzeChanges(currentProgram);

        // 3. names
        Map<Long, List<Row>> named = new TreeMap<>();
        for (String src : anchored)
            for (Row r : bySource.get(src))
                if (!r.name.isEmpty()) named.computeIfAbsent(r.va, k -> new ArrayList<>()).add(r);
        for (Map.Entry<Long, List<Row>> e : named.entrySet()) {
            if (monitor.isCancelled()) break;
            Address a = toAddr(e.getKey());
            Function f = getFunctionAt(a);
            if (f == null) { count("name_no_function"); continue; }
            if (f.isThunk()) continue; // an import thunk: named after what it jumps to
            Row mangled = null, decomp = null;
            boolean ambiguous = false;
            for (Row r : e.getValue()) {
                if (r.source.equals("decomp")) {
                    if (r.note.equals("ambiguous")) ambiguous = true;
                    else decomp = r;
                } else if (mangled == null || r.source.equals("liberty")) mangled = r;
            }
            String cur = f.getName(true);
            SourceType src = f.getSymbol().getSource();
            if (src != SourceType.DEFAULT) {
                for (Row r : e.getValue())
                    if (!r.note.equals("ambiguous") && !fold(r.name).equals(fold(cur))) {
                        count("conflict_" + r.source);
                        log("conflict", e.getKey(), cur + " (" + src + ")", r.name, r.source + " " + r.where);
                    } else if (!r.note.equals("ambiguous")) count("agree_" + r.source);
                // a name an earlier run of the map gave: the `this` step again (it may be newer than that run)
                if (decomp != null && f.getTags().stream().anyMatch(t -> t.getName().equals("MAP_DECOMP"))) {
                    String q = decomp.name.replace(' ', '_');
                    int qk = q.lastIndexOf("::");
                    try {
                        thisCall(f, decomp, qk > 0 ? q.substring(0, qk) : null);
                    } catch (Exception ex) {
                        log("this failed", e.getKey(), cur, decomp.name, ex.getMessage());
                    }
                }
                continue;
            }
            if (ambiguous && mangled == null) { count("name_ambiguous_decomp"); log("skipped: two Decomp names", e.getKey(), cur, "", ""); continue; }
            if (mangled != null && !mangled.name.startsWith("?")) { // a plain name (a C function, IDA's library match)
                try {
                    f.setName(mangled.name, SourceType.IMPORTED);
                    f.addTag("MAP_" + mangled.source.toUpperCase());
                    setMapPlate(a, "map: " + mangled.source + " " + mangled.name);
                    count("named_" + mangled.source);
                } catch (Exception ex) {
                    count("name_failed_" + mangled.source);
                    log("name failed", e.getKey(), cur, mangled.name, ex.getMessage());
                }
                continue;
            }
            if (mangled != null) {
                String plateBefore = getPlateComment(a);
                DemanglerCmd cmd = new DemanglerCmd(a, mangled.name);
                boolean ok = cmd.applyTo(currentProgram, monitor);
                f = getFunctionAt(a);
                if (!ok || f == null || f.getSymbol().getSource() == SourceType.DEFAULT) {
                    count("name_demangle_failed_" + mangled.source);
                    log("demangle failed", e.getKey(), cur, mangled.name, String.valueOf(cmd.getStatusMsg()));
                    if (decomp == null) continue;
                } else {
                    setPlateComment(a, plateBefore);
                    f.addTag("MAP_" + mangled.source.toUpperCase());
                    setMapPlate(a, "map: " + mangled.source + " " + mangled.name);
                    count("named_" + mangled.source);
                    if (decomp != null && !fold(decomp.name).equals(fold(f.getName(true)))) {
                        count("conflict_decomp");
                        log("conflict", e.getKey(), f.getName(true) + " (" + mangled.source + ")", decomp.name, "decomp " + decomp.where);
                    } else if (decomp != null) count("agree_decomp");
                    continue;
                }
            }
            // a Decomp name
            String full = decomp.name.replace(' ', '_');
            int k = full.lastIndexOf("::");
            String ns = k > 0 ? full.substring(0, k) : null, base = k > 0 ? full.substring(k + 2) : full;
            try {
                if (ns != null) f.setParentNamespace(NamespaceUtils.createNamespaceHierarchy(ns, null, currentProgram, SourceType.IMPORTED));
                thisCall(f, decomp, ns);
                f.setName(base, SourceType.IMPORTED);
                f.addTag("MAP_DECOMP");
                setMapPlate(a, "map: decomp " + decomp.where);
                count("named_decomp");
            } catch (Exception ex) {
                count("name_failed_decomp");
                log("name failed", e.getKey(), cur, decomp.name, ex.getMessage());
            }
        }

        // 4a. the SDKs' vftables and layouts (map_sdk.js), before Decomp's layouts (a structure the SDK step applied is kept)
        DataTypeManager sdtm = currentProgram.getDataTypeManager();
        Map<String, VtMatch> vt = sdkVtables(dir);
        sdkLayouts(dir, vt, sdtm);

        // 4. layouts
        Map<String, Layout> layouts = new LinkedHashMap<>();
        for (String[] c : readTsv(dir.resolve("layouts.tsv"))) {
            if (!c[0].equals(prog) && !c[0].equals("*")) continue;
            Layout l = layouts.computeIfAbsent(c[1], x -> new Layout());
            l.name = c[1];
            l.mod = c[0];
            l.base = c[2];
            if (!c[3].isEmpty()) l.size = Long.decode(c[3]);
            Member m = new Member();
            m.off = Long.decode(c[4]);
            m.type = c[5];
            m.name = c[6];
            m.count = c[7];
            m.where = c[8];
            l.members.add(m);
            if (l.where == null) l.where = c[8];
        }
        DataTypeManager dtm = currentProgram.getDataTypeManager();
        Map<String, Structure> built = new HashMap<>();
        // this binary's own structs; a shared one (src\include, "*") only where the program already knows the name (a
        // class, or a structure the demangler left empty) or a struct built here holds it
        for (Layout l : layouts.values())
            if (l.mod.equals(prog) || classOf(l.name) != null || emptyNamed(l.name, dtm) != null)
                build(l.name, layouts, built, dtm, new HashSet<>());

        // 5. Decomp's data labels (map_decomp.js 4th table)
        dataLabels(dir, prog);
    }

    // ---------------------------------------------------------------------------------------------------------------
    // The SDKs (map_sdk.ps1 / map_sdk.js): vftables, layouts. Every fact carries its standing: "code" (the binary's code
    // agrees: an allocation of exactly the SDK's size right before a call of the class's constructor), "data" (the binary's
    // data agrees: the class's vftable has exactly the SDK's slot count, and its exported slots carry the SDK's names - pure
    // slots and folded stubs left out, the SDK's methods in another order recorded in the binary's order), or
    // "guess" (the SDK's word alone). A binary that disagrees stops the SDK for that class here (logged).

    static class VtRow {
        String sdk, cls, forBase, method, mangled, where, sym;
        int slot, slots;
    }

    static class VtMatch { // one SDK vftable in this program
        Address at;
        int binSlots, sdkSlots;
        String how, status; // status: matched / mismatch / contradicted
        List<VtRow> rows = new ArrayList<>();
        Function[] targets;
        // a slot-order difference (the lead, 5 Dec 2026: recorded as the binary's order, the SDK's beside it, never forced):
        // binary slot -> the exported name the binary has there, which the SDK puts at another slot; the span holds both
        Map<Integer, String> binOrder = new TreeMap<>();
        Map<Integer, String> agreed = new HashMap<>(); // slot -> the exported name that agrees with the SDK's
        Set<Integer> untyped = new HashSet<>(); // folded / pure / differing slots: the _vtbl member keeps a plain pointer
        int spanLo = -1, spanHi = -1;

        boolean inSpan(int slot) {
            return spanLo >= 0 && slot >= spanLo && slot <= spanHi;
        }
    }

    // the names the binary itself gives a slot's function: its exported decorated names (a folded body carries one per
    // method it serves: 0x628F050 in Common.dll is EngineObject::create_instance, JustifyNode::Execute and 7 more), else a
    // name flexe.h / docs\game / the loader gave it; folded (last component) - none for a map-named or default-named one
    private Set<String> binaryNames(Function g, StringBuilder display) {
        Set<String> out = new TreeSet<>();
        for (ghidra.program.model.symbol.Symbol s : currentProgram.getSymbolTable().getSymbols(g.getEntryPoint()))
            if (s.getSource() == SourceType.IMPORTED && s.getName().startsWith("?")) out.add(fold(s.getName()));
        out.remove("");
        if (out.isEmpty() && g.getSymbol().getSource() != SourceType.DEFAULT && g.getTags().stream().noneMatch(t -> t.getName().startsWith("MAP_"))
                && !g.getName().startsWith("FUN_") && !g.getName().startsWith("Unwind@"))
            out.add(fold(g.getName(true)));
        display.append(g.getName(true));
        return out;
    }

    // slot r holds, in the binary, the method the SDK puts at slot s
    private static void reorder(VtMatch m, VtRow r, int s, String binaryName, StringBuilder order) {
        m.binOrder.put(r.slot, binaryName);
        m.spanLo = m.spanLo < 0 ? Math.min(r.slot, s) : Math.min(m.spanLo, Math.min(r.slot, s));
        m.spanHi = Math.max(m.spanHi, Math.max(r.slot, s));
        order.append(" ").append(r.slot).append(":").append(binaryName).append("/").append(r.method);
    }

    // a decorated name with its access letter masked (the export says private virtual, ?x@C@@EAE..., the SDK public, UAE)
    private static String declKey(String mangled) {
        int k = mangled.indexOf("@@");
        return k < 0 || k + 2 >= mangled.length() ? mangled : mangled.substring(0, k + 2) + "*" + mangled.substring(k + 3);
    }

    private static boolean isPurecall(Function g) {
        return g.getName().toLowerCase().contains("purecall");
    }

    private static final java.util.Set<String> SDK_TARGETS = java.util.Set.of("Common.dll", "Server.dll", "DALib.dll", "Freelancer.exe");
    private static final CategoryPath SDK_CAT = new CategoryPath("/FLvibed/sdk");

    private List<Namespace> namespacesOf(String qname) {
        try {
            List<Namespace> l = NamespaceUtils.getNamespaceByPath(currentProgram, null, qname);
            return l == null ? List.of() : l;
        } catch (Exception e) {
            return List.of();
        }
    }

    private List<Function> functionsNamed(String qname) { // functions (and external functions) named exactly ns::name
        List<Function> out = new ArrayList<>();
        int k = qname.lastIndexOf("::");
        String ns = k > 0 ? qname.substring(0, k) : null, base = k > 0 ? qname.substring(k + 2) : qname;
        List<Namespace> nss = ns == null ? List.of(currentProgram.getGlobalNamespace()) : namespacesOf(ns);
        for (Namespace n : nss)
            for (ghidra.program.model.symbol.Symbol s : currentProgram.getSymbolTable().getSymbols(base, n))
                if (s.getObject() instanceof Function f) out.add(f);
        return out;
    }

    // the vftable's first slot: its exported decorated symbol, else for the primary one the constant every constructor
    // and destructor of the class stores at [this] last (first, for a destructor); null when none or they differ
    private Address findVftable(String cls, String sym, boolean primary, StringBuilder how) {
        if (!sym.isEmpty()) {
            for (ghidra.program.model.symbol.Symbol s : currentProgram.getSymbolTable().getGlobalSymbols(sym))
                if (s.getAddress().isMemoryAddress()) { how.append("symbol " + sym); return s.getAddress(); }
        }
        if (!primary) return null;
        String last = cls.substring(cls.lastIndexOf("::") + 2 > 1 ? cls.lastIndexOf("::") + 2 : 0);
        Set<Address> found = new HashSet<>();
        for (String fn : new String[] {cls + "::" + last, cls + "::~" + last}) {
            boolean dtor = fn.contains("::~");
            for (Function f : functionsNamed(fn)) {
                if (f.isThunk() || f.isExternal()) continue;
                Address pick = null;
                for (Instruction ins : currentProgram.getListing().getInstructions(f.getBody(), true)) {
                    if (!ins.getMnemonicString().equals("MOV") || ins.getNumOperands() != 2) continue;
                    Object[] o0 = ins.getOpObjects(0);
                    if (o0.length != 1 || !(o0[0] instanceof ghidra.program.model.lang.Register)) continue; // [reg] only, no displacement
                    if ((ins.getOperandType(0) & ghidra.program.model.lang.OperandType.ADDRESS) == 0
                            && (ins.getOperandType(0) & ghidra.program.model.lang.OperandType.DYNAMIC) == 0) continue;
                    Object[] o1 = ins.getOpObjects(1);
                    if (o1.length != 1 || !(o1[0] instanceof ghidra.program.model.scalar.Scalar sc)) continue;
                    Address v = toAddr(sc.getUnsignedValue());
                    if (!looksLikeVftable(v)) continue;
                    pick = v;
                    if (dtor) break; // a destructor stores its own vftable first
                }
                if (pick != null) found.add(pick);
            }
        }
        if (found.size() != 1) return null;
        how.append("constructor store");
        return found.iterator().next();
    }

    // a slot's function, made where the slot points at code no function holds - only for a vftable whose slot count the
    // SDK confirmed: counting must not create (a count past the SDK's end read the pointer after CRemotePhysicsSimulation's
    // vftable, and the function made there split FUN_00504e60 in Freelancer.exe, 5 Dec 2026)
    private Function slotTarget(Address slot) {
        try {
            if (!slotIsCode(slot)) return null;
            Address t = toAddr(getInt(slot) & 0xFFFFFFFFL);
            Function f = getFunctionAt(t);
            return f != null ? f : createFunction(t, null);
        } catch (Exception e) {
            return null;
        }
    }

    private boolean slotIsCode(Address slot) { // read only: a function's entry, or an instruction no function holds
        try {
            Address t = toAddr(getInt(slot) & 0xFFFFFFFFL);
            MemoryBlock b = currentProgram.getMemory().getBlock(t);
            if (b == null || !b.isExecute()) return false;
            return getFunctionAt(t) != null || getInstructionAt(t) != null && getFunctionContaining(t) == null;
        } catch (Exception e) {
            return false;
        }
    }

    private boolean looksLikeVftable(Address v) {
        MemoryBlock b = currentProgram.getMemory().getBlock(v);
        return b != null && !b.isExecute() && b.isInitialized() && slotIsCode(v);
    }

    private int binarySlots(Address at, int limit) { // code pointers in a row, up to the next symbol that is not default
        int n = 0;
        for (; n < limit + 8; n++) {
            Address a = at.add(4L * n);
            if (n > 0) {
                ghidra.program.model.symbol.Symbol s = getSymbolAt(a);
                if (s != null && s.getSource() != SourceType.DEFAULT) break;
            }
            if (!slotIsCode(a)) break;
        }
        return n;
    }

    private Map<String, VtMatch> sdkVtables(Path dir) throws Exception {
        Map<String, VtMatch> byKey = new LinkedHashMap<>();
        Map<String, String> firstBase = new HashMap<>();
        for (String[] c : readTsv(dir.resolve("sdk_layouts.tsv"))) firstBase.putIfAbsent(c[1], c[2]);
        for (String[] c : readTsv(dir.resolve("sdk_vtables.tsv"))) {
            VtRow r = new VtRow();
            r.sdk = c[0]; r.cls = c[1]; r.forBase = c[2]; r.slot = Integer.parseInt(c[3]); r.slots = Integer.parseInt(c[4]);
            r.method = c[5]; r.mangled = c[6]; r.where = c[7]; r.sym = c.length > 8 ? c[8] : "";
            byKey.computeIfAbsent(r.cls + "\u0000" + r.forBase, k -> new VtMatch()).rows.add(r);
        }
        Map<String, VtMatch> out = new LinkedHashMap<>();
        // function -> the method names proposed for it (a stub several slots share is named by none)
        Map<Function, Set<String>> proposals = new HashMap<>();
        // pass 1: every SDK vftable found here with the SDK's slot count, its slots' functions, and the method names all of
        // those tables give each function (one body behind slots of different methods = a folded stub)
        Map<Function, Set<String>> sdkNames = new HashMap<>();
        for (Map.Entry<String, VtMatch> e : byKey.entrySet()) {
            if (monitor.isCancelled()) break;
            VtMatch m = e.getValue();
            VtRow r0 = m.rows.get(0);
            m.sdkSlots = r0.slots;
            boolean primary = r0.forBase.isEmpty() || r0.forBase.equals(firstBase.getOrDefault(r0.cls, ""));
            StringBuilder how = new StringBuilder();
            m.at = findVftable(r0.cls, r0.sym, primary, how);
            if (m.at == null) continue;
            m.how = how.toString();
            m.binSlots = binarySlots(m.at, m.sdkSlots);
            out.put(e.getKey(), m);
            if (m.binSlots != m.sdkSlots) {
                m.status = "mismatch";
                count("sdk_vtable_mismatch");
                log("sdk vtable: slot count differs", m.at.getOffset(), (m.binSlots >= m.sdkSlots + 8 ? "at least " : "") + m.binSlots + " in the binary (" + m.how + ")", r0.cls + (r0.forBase.isEmpty() ? "" : " for " + r0.forBase), m.sdkSlots + " in " + r0.sdk);
                continue;
            }
            m.targets = new Function[m.sdkSlots];
            for (VtRow r : m.rows) {
                Function f = slotTarget(m.at.add(4L * r.slot));
                m.targets[r.slot] = f;
                if (f == null || r.method.isEmpty() || r.method.endsWith("{dtor}")) continue;
                sdkNames.computeIfAbsent(f.isThunk() ? f.getThunkedFunction(true) : f, k -> new HashSet<>()).add(fold(r.method));
            }
        }
        // pass 2: each table's exported slot names against the SDK's
        for (Map.Entry<String, VtMatch> e : out.entrySet()) {
            if (monitor.isCancelled()) break;
            VtMatch m = e.getValue();
            if (m.targets == null) continue;
            VtRow r0 = m.rows.get(0);
            int agree = 0, disagree = 0, folded = 0, pure = 0;
            StringBuilder why = new StringBuilder(), order = new StringBuilder();
            Set<Integer> differ = new TreeSet<>();
            Map<String, List<Object[]>> pending = new TreeMap<>(); // a differing slot's binary name -> {row, display name}
            Map<String, Set<Integer>> sdkSlotsOf = new HashMap<>(), sdkDecl = new HashMap<>(); // name / decorated name -> the SDK's slots
            for (VtRow r : m.rows) {
                if (r.method.isEmpty() || r.method.endsWith("{dtor}")) continue;
                sdkSlotsOf.computeIfAbsent(fold(r.method), k -> new TreeSet<>()).add(r.slot);
                if (!r.mangled.isEmpty()) sdkDecl.computeIfAbsent(declKey(r.mangled), k -> new TreeSet<>()).add(r.slot);
            }
            for (VtRow r : m.rows) {
                Function f = m.targets[r.slot];
                if (f == null || r.method.isEmpty() || r.method.endsWith("{dtor}")) continue;
                Function g = f.isThunk() ? f.getThunkedFunction(true) : f;
                // left out of the count (the lead, 5 Dec 2026): a pure slot (_purecall) and a folded stub - one body the
                // binary exports under more than one method name, or that the SDK tables give more than one method name
                // (the linker folded identical bodies: Common.dll 0x628F050 is EngineObject::create_instance and 8 more)
                if (isPurecall(g)) { pure++; m.untyped.add(r.slot); continue; }
                StringBuilder disp = new StringBuilder();
                Set<String> names = binaryNames(g, disp); // the anchor: what the binary itself calls this slot's function
                if (names.isEmpty()) continue;
                if (names.size() > 1 || sdkNames.getOrDefault(g, Set.of()).size() > 1) { folded++; m.untyped.add(r.slot); continue; }
                String b = names.iterator().next();
                if (b.equals(fold(r.method))) { agree++; m.agreed.put(r.slot, disp.toString()); continue; }
                // the SDK has this very method at one other slot: by its decorated name (overloads), else by a name it
                // gives one slot only
                Set<Integer> elsewhere = new TreeSet<>();
                for (ghidra.program.model.symbol.Symbol s : currentProgram.getSymbolTable().getSymbols(g.getEntryPoint()))
                    if (s.getSource() == SourceType.IMPORTED && s.getName().startsWith("?")) elsewhere.addAll(sdkDecl.getOrDefault(declKey(s.getName()), Set.of()));
                if (elsewhere.size() == 1 && !elsewhere.contains(r.slot)) {
                    reorder(m, r, elsewhere.iterator().next(), disp.toString(), order);
                    continue;
                }
                pending.computeIfAbsent(b, k -> new ArrayList<>()).add(new Object[] {r, disp.toString()});
            }
            // by name: the binary's slots of one method name that differ, against the SDK's slots of that name whose
            // binary slot does not already agree; as many of each = the same methods in another order (in slot order:
            // CEqObj's two disconnect overloads, binary 47-48, the SDK's 41-42); else they differ
            for (Map.Entry<String, List<Object[]>> p : pending.entrySet()) {
                List<Integer> free = new ArrayList<>();
                for (int s : sdkSlotsOf.getOrDefault(p.getKey(), Set.of()))
                    if (!m.agreed.containsKey(s)) free.add(s);
                boolean same = free.size() == p.getValue().size();
                for (int i = 0; i < p.getValue().size(); i++) {
                    VtRow r = (VtRow) p.getValue().get(i)[0];
                    String disp = (String) p.getValue().get(i)[1];
                    if (same) { reorder(m, r, free.get(i), disp, order); continue; }
                    disagree++;
                    differ.add(r.slot);
                    m.untyped.add(r.slot);
                    why.append(" ").append(r.slot).append(":").append(disp).append("/").append(r.method);
                }
            }
            int anchored = agree + m.binOrder.size(); // a reordered slot still names one of this class's methods
            String left = folded + " folded stubs and " + pure + " pure slots left out";
            // a slot-order difference is recorded only when it is a clean one: no slot inside it that no SDK row names
            boolean unclean = differ.stream().anyMatch(m::inSpan);
            if (unclean || disagree > 0 && disagree * 4 > anchored) { // more than a fifth of the named slots disagree: not this class's table
                m.status = "contradicted";
                m.binOrder.clear(); m.spanLo = m.spanHi = -1;
                count("sdk_vtable_contradicted");
                log("sdk vtable: exported slot names disagree", m.at.getOffset(), agree + " agree, " + anchored + " with the reordered; " + left
                        + (unclean ? "; a differing slot inside the other order" : ""), r0.cls, why.toString().trim() + (order.length() > 0 ? "; other order:" + order : ""));
                continue;
            }
            m.status = "matched";
            count("sdk_vtable_matched");
            if (!m.binOrder.isEmpty()) count("sdk_vtable_reordered");
            if (anchored + disagree == 0) count("sdk_vtable_no_anchor");
            log("sdk vtable: matched", m.at.getOffset(), m.binSlots + " slots (" + m.how + ")", r0.cls + (r0.forBase.isEmpty() ? "" : " for " + r0.forBase),
                    (anchored + disagree == 0 ? "no exported anchor (slot count only); " : "") + agree + " exported slot names agree, " + disagree + " differ:" + why
                    + "; " + left + (m.binOrder.isEmpty() ? "" : "; slots " + m.spanLo + "-" + m.spanHi + " in the binary's order (binary/SDK):" + order));
            for (VtRow r : m.rows) {
                Function f = m.targets[r.slot];
                if (f == null || f.isThunk() || f.isExternal() || r.mangled.isEmpty() || m.inSpan(r.slot)) continue;
                proposals.computeIfAbsent(f, k -> new HashSet<>()).add(fold(r.method.replace("{dtor}", "~")));
            }
        }
        // name and type the slots' functions: a default name, or a map name (no prototype yet) that agrees
        for (VtMatch m : out.values()) {
            if (!"matched".equals(m.status)) continue;
            for (VtRow r : m.rows) {
                Function f = m.targets[r.slot];
                if (f == null || f.isThunk() || f.isExternal() || r.mangled.isEmpty()) continue;
                if (m.inSpan(r.slot)) { count("sdk_slot_reordered_span"); continue; } // the SDK's name is not this slot's there
                if (proposals.getOrDefault(f, Set.of()).size() > 1) { count("sdk_slot_shared"); continue; }
                if (f.getTags().stream().anyMatch(t -> t.getName().equals("MAP_SDK"))) continue; // done (another vftable, or an earlier run)
                SourceType src = f.getSymbol().getSource();
                boolean mapName = f.getTags().stream().anyMatch(t -> t.getName().startsWith("MAP_"));
                boolean dtorSlot = r.method.endsWith("{dtor}");
                if (src != SourceType.DEFAULT && !mapName) { count("sdk_slot_named_already"); continue; }
                if (src != SourceType.DEFAULT && f.getSignatureSource() != SourceType.DEFAULT) { count("sdk_slot_typed_already"); continue; }
                if (src != SourceType.DEFAULT && !dtorSlot && !fold(f.getName(true)).equals(fold(r.method))) {
                    count("sdk_slot_conflict");
                    log("sdk slot: other name", f.getEntryPoint().getOffset(), f.getName(true), r.method, r.sdk + " " + r.cls + " slot " + r.slot);
                    continue;
                }
                String plateBefore = getPlateComment(f.getEntryPoint());
                DemanglerCmd cmd = new DemanglerCmd(f.getEntryPoint(), r.mangled);
                if (!cmd.applyTo(currentProgram, monitor)) {
                    count("sdk_slot_demangle_failed");
                    log("sdk slot: demangle failed", f.getEntryPoint().getOffset(), f.getName(true), r.mangled, String.valueOf(cmd.getStatusMsg()));
                    continue;
                }
                f = getFunctionAt(f.getEntryPoint());
                setPlateComment(f.getEntryPoint(), plateBefore);
                f.addTag("MAP_SDK");
                setMapPlate(f.getEntryPoint(), "map: sdk " + r.sdk + " " + r.cls + " vftable slot " + r.slot + " (data: the binary's vftable has the SDK's "
                        + m.sdkSlots + " slots) " + r.where);
                count(src == SourceType.DEFAULT ? "sdk_slot_named_typed" : "sdk_slot_typed");
            }
        }
        return out;
    }

    // sizes the binary allocates right before calling the class's constructor: push <size>; call operator new; ...; call ctor
    private Map<Long, Address> allocSizes(String cls) { // size -> the lowest call site of the constructor that allocates it
        Map<Long, Address> sizes = new TreeMap<>();
        String last = cls.contains("::") ? cls.substring(cls.lastIndexOf("::") + 2) : cls;
        List<Function> ctors = new ArrayList<>(functionsNamed(cls + "::" + last));
        for (Function f : ctors) {
            // the call sites: direct calls, calls of its thunks, and calls through the import table (the pointer the
            // external's reference comes from)
            Set<Address> targets = new HashSet<>();
            targets.add(f.getEntryPoint());
            Address[] th = f.getFunctionThunkAddresses(true);
            if (th != null) targets.addAll(java.util.Arrays.asList(th));
            if (f.isExternal())
                for (ghidra.program.model.symbol.Reference ref : currentProgram.getReferenceManager().getReferencesTo(f.getEntryPoint())) targets.add(ref.getFromAddress());
            List<Address> sites = new ArrayList<>();
            for (Address t : targets)
                for (ghidra.program.model.symbol.Reference ref : currentProgram.getReferenceManager().getReferencesTo(t)) {
                    Instruction ci = getInstructionAt(ref.getFromAddress());
                    if (ci != null && ci.getFlowType().isCall()) sites.add(ref.getFromAddress());
                }
            for (Address site : sites) {
                Instruction ins = getInstructionAt(site);
                for (int i = 0; ins != null && i < 12; i++) {
                    ins = ins.getPrevious();
                    if (ins == null || !ins.getFlowType().isCall()) continue;
                    if (!callsOperatorNew(ins)) break;
                    if (!thisFromNew(ins, site)) break; // a stack object after an unrelated new (INI_Reader at 0x631C292, 5 Dec 2026)
                    Instruction p = ins.getPrevious();
                    for (int j = 0; p != null && j < 4; j++, p = p.getPrevious())
                        if (p.getMnemonicString().equals("PUSH") && p.getOpObjects(0).length == 1 && p.getOpObjects(0)[0] instanceof ghidra.program.model.scalar.Scalar sc) {
                            sizes.merge(sc.getUnsignedValue(), site, (a, b) -> a.compareTo(b) <= 0 ? a : b);
                            break;
                        }
                    break;
                }
            }
        }
        return sizes;
    }

    // the constructor's this (ECX at the call) is the new's result: EAX after the new, through register moves only
    private boolean thisFromNew(Instruction newCall, Address ctorCall) {
        Set<String> holds = new HashSet<>(Set.of("EAX"));
        for (Instruction i = newCall.getNext(); i != null && i.getAddress().compareTo(ctorCall) < 0; i = i.getNext()) {
            String mn = i.getMnemonicString();
            if (i.getNumOperands() < 1 || !(i.getOpObjects(0).length == 1 && i.getOpObjects(0)[0] instanceof ghidra.program.model.lang.Register r0)
                    || (i.getOperandType(0) & ghidra.program.model.lang.OperandType.REGISTER) == 0) continue; // writes no register
            if (mn.equals("PUSH") || mn.equals("CMP") || mn.equals("TEST")) continue;
            String dst = r0.getBaseRegister().getName();
            boolean fromHeld = mn.equals("MOV") && i.getNumOperands() == 2 && i.getOpObjects(1).length == 1
                    && i.getOpObjects(1)[0] instanceof ghidra.program.model.lang.Register r1 && (i.getOperandType(1) & ghidra.program.model.lang.OperandType.REGISTER) != 0
                    && holds.contains(r1.getBaseRegister().getName());
            if (fromHeld) holds.add(dst);
            else holds.remove(dst);
        }
        return holds.contains("ECX");
    }

    private boolean isNewName(String n) {
        return n != null && (n.equals("operator_new") || n.equals("operator new") || n.equals("??2@YAPAXI@Z") || n.equals("new") || n.endsWith("::operator_new"));
    }

    private boolean callsOperatorNew(Instruction ins) { // a call of operator new: direct, through a thunk, or through the import table
        for (Address t : ins.getFlows()) {
            Function c = getFunctionAt(t);
            if (c != null && c.isThunk()) c = c.getThunkedFunction(true);
            if (c != null && isNewName(c.getName())) return true;
        }
        for (ghidra.program.model.symbol.Reference r : ins.getReferencesFrom()) {
            Address to = r.getToAddress();
            Function c = getFunctionAt(to);
            if (c != null && c.isThunk()) c = c.getThunkedFunction(true);
            if (c != null && isNewName(c.getName())) return true;
            ghidra.program.model.symbol.Symbol s = getSymbolAt(to);
            if (s != null && isNewName(s.getName())) return true;
            for (ghidra.program.model.symbol.Reference r2 : currentProgram.getReferenceManager().getReferencesFrom(to))
                if (r2.isExternalReference()) {
                    ghidra.program.model.symbol.Symbol es = currentProgram.getSymbolTable().getPrimarySymbol(r2.getToAddress());
                    if (es != null && isNewName(es.getName())) return true;
                }
        }
        return false;
    }

    static class SdkLayout {
        String name, base, where, sdk, vsDecomp, decompName;
        long size;
        int vfslots;
        List<Member> members = new ArrayList<>();
    }

    private void sdkLayouts(Path dir, Map<String, VtMatch> vt, DataTypeManager dtm) throws Exception {
        Map<String, SdkLayout> lays = new LinkedHashMap<>();
        for (String[] c : readTsv(dir.resolve("sdk_layouts.tsv"))) {
            SdkLayout l = lays.computeIfAbsent(c[1], x -> new SdkLayout());
            l.name = c[1]; l.base = c[2]; l.size = Long.decode(c[3]); l.where = c[8]; l.sdk = c[9];
            l.vfslots = c[10].isEmpty() ? 0 : Integer.parseInt(c[10]);
            l.vsDecomp = c.length > 11 ? c[11] : ""; l.decompName = c.length > 12 ? c[12] : "";
            Member m = new Member();
            m.off = Long.decode(c[4]); m.type = c[5]; m.name = c[6]; m.count = c[7]; m.where = c[8];
            l.members.add(m);
        }
        if (lays.isEmpty()) return;
        Map<String, String> byLast = new HashMap<>(); // a type spelled without its namespace
        for (String n : lays.keySet()) {
            String last = n.substring(n.lastIndexOf("::") + 2 > 1 ? n.lastIndexOf("::") + 2 : 0);
            byLast.merge(last, n, (a, b) -> "");
        }
        Map<String, Structure> built = new HashMap<>();
        String prog = currentProgram.getName();
        for (SdkLayout l : lays.values()) {
            if (monitor.isCancelled()) break;
            boolean known = !namespacesOf(l.name).isEmpty() || emptyNamed(l.name, dtm) != null || sdkFilled(l.name, dtm) != null;
            if (!known && !SDK_TARGETS.contains(prog)) continue;
            try {
                sdkBuild(l.name, lays, byLast, vt, built, dtm, new HashSet<>(), true);
            } catch (Exception ex) {
                count("sdk_layout_failed");
                log("sdk layout: failed", 0, "", l.name, String.valueOf(ex.getMessage()));
            }
        }
    }

    // the standing of one SDK layout in this program; null = the binary disagrees (logged)
    private String sdkStanding(SdkLayout l, Map<String, VtMatch> vt) throws Exception {
        String standing = "guess (the SDK's word; no binary check)";
        VtMatch m = null;
        for (Map.Entry<String, VtMatch> e : vt.entrySet())
            if (e.getKey().startsWith(l.name + "\u0000") && (m == null || e.getKey().equals(l.name + "\u0000") || e.getKey().equals(l.name + "\u0000" + l.base))) m = e.getValue();
        if (m != null) {
            if (!"matched".equals(m.status)) {
                count("sdk_layout_binary_disagrees");
                log("sdk layout: vftable " + m.status, m.at.getOffset(), m.binSlots + " slots in the binary", l.name, m.sdkSlots + " in " + l.sdk);
                return null;
            }
            standing = "data (its vftable at 0x" + Long.toHexString(m.at.getOffset()) + " has the SDK's " + m.sdkSlots + " slots"
                    + (m.binOrder.isEmpty() ? "" : "; slots " + m.spanLo + "-" + m.spanHi + " in the binary's order, the SDK's differs") + ")";
        }
        Map<Long, Address> alloc = allocSizes(l.name);
        Set<Long> sizes = alloc.keySet();
        // a larger allocation is a derived class whose constructor calls this one (inlined): no evidence either way
        if (!sizes.isEmpty() && (sizes.contains(l.size) || sizes.stream().anyMatch(x -> x < l.size))) {
            if (!sizes.contains(l.size)) {
                count("sdk_layout_size_disagrees");
                long small = sizes.stream().filter(x -> x < l.size).findFirst().get();
                StringBuilder all = new StringBuilder();
                for (Map.Entry<Long, Address> e : alloc.entrySet()) all.append(all.length() > 0 ? ", " : "").append("0x").append(Long.toHexString(e.getKey())).append(" at ").append(e.getValue());
                log("sdk layout: allocation size differs", alloc.get(small).getOffset(), "new(" + all + ") before its constructor", l.name, "0x" + Long.toHexString(l.size) + " in " + l.sdk);
                return null;
            }
            standing = "code (new(0x" + Long.toHexString(l.size) + ") before its constructor" + (m != null ? "; vftable " + m.sdkSlots + " slots" : "") + ")";
        }
        return standing;
    }

    private Structure sdkBuild(String name, Map<String, SdkLayout> lays, Map<String, String> byLast, Map<String, VtMatch> vt,
            Map<String, Structure> built, DataTypeManager dtm, Set<String> busy, boolean top) throws Exception {
        if (built.containsKey(name)) return built.get(name);
        SdkLayout l = lays.get(name);
        if (l == null || !busy.add(name)) return null;
        String standing = sdkStanding(l, vt);
        if (standing == null) { built.put(name, null); busy.remove(name); return null; }
        List<Namespace> nss = namespacesOf(name);
        GhidraClass gc = null;
        for (Namespace n : nss) if (n instanceof GhidraClass c) gc = c;
        if (gc == null && !nss.isEmpty() && nss.get(0).getSymbol().getSymbolType() == ghidra.program.model.symbol.SymbolType.NAMESPACE) {
            try { gc = NamespaceUtils.convertNamespaceToClass(nss.get(0)); } catch (Exception ex) { gc = null; }
        }
        String last = name.substring(name.lastIndexOf("::") + 2 > 1 ? name.lastIndexOf("::") + 2 : 0);
        Structure target = gc != null ? VariableUtilities.findOrCreateClassStruct(gc, dtm) : sdkFilled(last, dtm);
        if (target == null && gc == null) target = emptyNamed(last, dtm);
        if (target == null) {
            CategoryPath cp = SDK_CAT;
            if (name.contains("::")) cp = new CategoryPath(SDK_CAT, name.substring(0, name.lastIndexOf("::")).split("::"));
            DataType have = dtm.getDataType(cp, last);
            target = have instanceof Structure st ? st : (Structure) dtm.addDataType(new StructureDataType(cp, last, 0, dtm), DataTypeConflictHandler.KEEP_HANDLER);
        }
        String desc = target.getDescription();
        boolean decompMade = desc != null && desc.startsWith("FLvibed map: Freelancer-Decomp");
        if (target.getNumDefinedComponents() > 1 && desc != null && !desc.startsWith("FLvibed map")) {
            count("sdk_layout_kept_existing");
            log("sdk layout: existing structure kept", 0, target.getPathName(), name, l.where);
            built.put(name, target); busy.remove(name); return target;
        }
        if (target.getNumDefinedComponents() > 1 && (desc == null || desc.isEmpty())) {
            count("sdk_layout_kept_existing");
            log("sdk layout: existing structure kept", 0, target.getPathName(), name, l.where);
            built.put(name, target); busy.remove(name); return target;
        }
        // beside a Decomp layout (decided from the table, not from what the project holds, so the order of runs does not
        // matter): the SDK's guess never displaces it; "data" not when they conflict; "code" (the size checked) always
        if (!l.vsDecomp.isEmpty() && (standing.startsWith("guess") || standing.startsWith("data") && "conflict".equals(l.vsDecomp))) {
            count("sdk_layout_left_to_decomp");
            log("sdk layout: left to Decomp's", 0, target.getPathName(), name, l.vsDecomp + ", standing " + standing.substring(0, standing.indexOf(' ')));
            built.put(name, null); busy.remove(name); return null;
        }
        built.put(name, target); // a pointer back into this struct resolves to it
        try {
        StructureDataType s = new StructureDataType(target.getCategoryPath(), target.getName(), (int) l.size, dtm);
        List<Member> ms = l.members;
        for (int i = 0; i < ms.size(); i++) {
            Member m = ms.get(i);
            long next = i + 1 < ms.size() ? ms.get(i + 1).off : l.size;
            long gap = Math.max(1, next - m.off);
            if (m.off >= l.size) continue;
            DataType t;
            // the primary vftable, also where a base owns it (CShip's vftable_EngineObject at +0: the table "for CEqObj")
            if (m.name.startsWith("vftable") && m.off == 0) t = vtblType(name, l, vt, dtm);
            else t = sdkType(m.type, lays, byLast, vt, built, dtm, busy);
            int n = 1;
            try { if (!m.count.isEmpty()) n = Integer.parseInt(m.count); } catch (NumberFormatException ex) { n = -1; }
            DataType put;
            if (t != null && t.getLength() > 0 && n > 0 && (long) t.getLength() * n <= gap)
                put = n == 1 ? t : new ArrayDataType(t, n, t.getLength(), dtm);
            else put = new ArrayDataType(Undefined1DataType.dataType, (int) Math.min(gap, l.size - m.off), 1, dtm);
            s.replaceAtOffset((int) m.off, put, put.getLength(), m.name, m.type + (m.count.isEmpty() ? "" : "[" + m.count + "]"));
        }
        s.setDescription("FLvibed map: SDK " + l.sdk + " " + l.where + "; standing: " + standing
                + (l.vsDecomp.isEmpty() ? "" : "; beside Decomp's " + l.decompName + ": " + l.vsDecomp + " (map\\sdk_vs_decomp.tsv)"));
        target.replaceWith(s);
        } catch (Exception ex) {
            // fails closed: a struct that embeds this one gets undefined bytes there, not the empty target (Quaternion, a
            // union, 5 Dec 2026: ten packets held it as a one-byte member)
            built.put(name, null); busy.remove(name);
            count("sdk_layout_failed");
            log("sdk layout: failed", 0, "", name, String.valueOf(ex.getMessage()));
            return null;
        }
        busy.remove(name);
        count("sdk_layout_" + standing.substring(0, standing.indexOf(' ')) + (decompMade ? "_over_decomp" : ""));
        if (top) log("sdk layout: applied", 0, target.getPathName(), name, standing);
        return target;
    }

    private DataType sdkType(String t, Map<String, SdkLayout> lays, Map<String, String> byLast, Map<String, VtMatch> vt,
            Map<String, Structure> built, DataTypeManager dtm, Set<String> busy) throws Exception {
        String s = t.replaceAll("\\b(const|volatile|struct|class|enum)\\b", " ").replaceAll("\\s+", " ").trim();
        int stars = 0;
        while (s.endsWith("*")) { stars++; s = s.substring(0, s.length() - 1).trim(); }
        DataType base = PRIM.get(s);
        String full = lays.containsKey(s) ? s : byLast.getOrDefault(s, "");
        if (base == null && !full.isEmpty()) {
            if (stars > 0 && busy.contains(full)) base = built.get(full);
            else base = sdkBuild(full, lays, byLast, vt, built, dtm, busy, false);
        }
        if (base == null && full.isEmpty() && stars == 0) base = projectType(s, dtm);
        if (stars == 0) return base;
        DataType p = base == null || base.getLength() <= 0 && !(base instanceof Structure) ? PointerDataType.dataType : new PointerDataType(base, 4, dtm);
        for (int i = 1; i < stars; i++) p = new PointerDataType(p, 4, dtm);
        return p;
    }

    // a member type no SDK layout gives (an enum, a class the SDKs only name): the project's own type of that name when
    // exactly one non-empty one exists (CShip's BaseWatcher target: Decomp's layout); else null (undefined bytes)
    private DataType projectType(String s, DataTypeManager dtm) {
        String last = s.contains("::") ? s.substring(s.lastIndexOf("::") + 2) : s;
        if (!last.matches("[A-Za-z_]\\w*")) return null;
        List<DataType> found = new ArrayList<>();
        dtm.findDataTypes(last, found);
        List<DataType> ok = new ArrayList<>();
        for (DataType d : found)
            if (d.getLength() > 1 && (d instanceof ghidra.program.model.data.Enum || d instanceof Structure st && st.getNumDefinedComponents() > 0)) ok.add(d);
        if (ok.size() != 1) return null;
        count("sdk_member_project_type");
        return ok.get(0);
    }

    // the vftable member: a pointer to a structure of the slots, each named by the SDK's method and typed with the slot
    // function's prototype where it has one
    private DataType vtblType(String cls, SdkLayout l, Map<String, VtMatch> vt, DataTypeManager dtm) {
        VtMatch m = vt.get(cls + "\u0000");
        if (m == null && !l.base.isEmpty()) m = vt.get(cls + "\u0000" + l.base);
        List<VtRow> rows = m != null ? m.rows : null;
        if (rows == null) return PointerDataType.dataType;
        String last = cls.substring(cls.lastIndexOf("::") + 2 > 1 ? cls.lastIndexOf("::") + 2 : 0);
        CategoryPath cp = new CategoryPath(SDK_CAT, "vtbl");
        StructureDataType v = new StructureDataType(cp, cls.replace("::", "_") + "_vtbl", 0, dtm);
        Set<String> used = new HashSet<>();
        for (VtRow r : rows) {
            String n = r.method.isEmpty() ? "slot_" + r.slot : r.method.endsWith("{dtor}") ? "scalar_deleting_dtor" : r.method.substring(r.method.lastIndexOf("::") + 2 > 1 ? r.method.lastIndexOf("::") + 2 : 0);
            String note = (r.method.isEmpty() ? "" : r.method + " ") + r.where;
            if (m.inSpan(r.slot)) { // the binary's order: its exported name where it has one, else the slot number
                String b = m.binOrder.getOrDefault(r.slot, m.agreed.get(r.slot));
                n = b != null ? b.substring(b.lastIndexOf("::") + 2 > 1 ? b.lastIndexOf("::") + 2 : 0) : "slot_" + r.slot;
                note = (b != null ? "binary order: " + b + "; " : "binary order (no single exported name here); ") + "the SDK has " + note;
            }
            if (!used.add(n)) n = n + "_" + r.slot;
            DataType pt = PointerDataType.dataType;
            Function f = "matched".equals(m.status) && m.targets != null ? m.targets[r.slot] : null;
            // not a folded stub's, a pure slot's or a differing function's prototype (0x628F050 would type create_instance
            // as JustifyNode::Execute)
            if (f != null && f.getSignatureSource() != SourceType.DEFAULT && !m.untyped.contains(r.slot))
                pt = new PointerDataType(new FunctionDefinitionDataType(f.getSignature()), 4, dtm);
            v.add(pt, 4, n, note);
        }
        v.setDescription("FLvibed map: SDK " + rows.get(0).sdk + " vftable of " + cls + ("matched".equals(m.status) ? " (the binary's, " + m.how + ")" : ""));
        DataType have = dtm.addDataType(v, DataTypeConflictHandler.REPLACE_HANDLER);
        return new PointerDataType(have, 4, dtm);
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Decomp's data labels (decomp_data.tsv: module, address, name, decomp, data, file:line, declared type): applied when
    // the rows of this program land in its data (90 %, none inside a function); a label only where the address has none
    // or a default one (DAT_, PTR_, s_...); the declared type only over undefined bytes.
    private void dataLabels(Path dir, String prog) throws Exception {
        List<String[]> rows = new ArrayList<>();
        for (String[] c : readTsv(dir.resolve("decomp_data.tsv"))) if (c[0].equals(prog)) rows.add(c);
        if (rows.isEmpty()) return;
        int inData = 0;
        for (String[] c : rows) {
            Address a = toAddr(Long.decode(c[1]));
            MemoryBlock b = currentProgram.getMemory().getBlock(a);
            if (b != null && !b.isExecute() && getFunctionContaining(a) == null) inData++;
        }
        boolean ok = inData * 10 >= rows.size() * 9;
        log("anchor", 0, "decomp data", ok ? "applied" : "SKIPPED", rows.size() + " rows, " + inData + " in data");
        if (!ok) { count("skipped_source_decomp_data"); return; }
        DataTypeManager dtm = currentProgram.getDataTypeManager();
        for (String[] c : rows) {
            if (monitor.isCancelled()) break;
            if (c[6].equals("ambiguous")) { count("data_ambiguous"); continue; }
            Address a = toAddr(Long.decode(c[1]));
            MemoryBlock b = currentProgram.getMemory().getBlock(a);
            if (b == null || b.isExecute()) { count("data_not_data"); continue; }
            String full = c[2];
            int k = full.lastIndexOf("::");
            String ns = k > 0 ? full.substring(0, k) : null, base = k > 0 ? full.substring(k + 2) : full;
            ghidra.program.model.symbol.Symbol have = getSymbolAt(a);
            if (have != null && have.getSource() != SourceType.DEFAULT) {
                if (fold(have.getName(true)).equals(fold(full))) count("data_agree");
                else { count("data_conflict"); log("data: other name", a.getOffset(), have.getName(true) + " (" + have.getSource() + ")", full, c[5]); }
            } else {
                try {
                    Namespace n = ns == null ? currentProgram.getGlobalNamespace() : NamespaceUtils.createNamespaceHierarchy(ns, null, currentProgram, SourceType.IMPORTED);
                    ghidra.program.model.symbol.Symbol s = currentProgram.getSymbolTable().createLabel(a, base, n, SourceType.IMPORTED);
                    s.setPrimary();
                    setMapPlate(a, "map: decomp " + c[5] + (c[6].isEmpty() ? "" : " (" + c[6] + ")"));
                    count("data_named");
                } catch (Exception ex) {
                    count("data_name_failed");
                    log("data: name failed", a.getOffset(), "", full, ex.getMessage());
                    continue;
                }
            }
            // the declared type, over undefined bytes only
            DataType t = dataType(c[6], dtm);
            if (t == null || t.getLength() <= 0) { count("data_type_unknown"); continue; }
            Data d = getDataAt(a);
            if (d != null && d.isDefined() && !(d.getDataType() instanceof ghidra.program.model.data.Undefined)) { count("data_type_kept"); continue; }
            boolean clear = true;
            Data before = getDataContaining(a);
            if (before != null && before.isDefined() && before.getMinAddress().compareTo(a) < 0) clear = false;
            for (Data x : currentProgram.getListing().getDefinedData(new ghidra.program.model.address.AddressSet(a, a.add(t.getLength() - 1)), true))
                if (!(x.getDataType() instanceof ghidra.program.model.data.Undefined)) { clear = false; break; }
            if (!clear || getInstructionContaining(a.add(t.getLength() - 1)) != null) { count("data_type_overlaps"); continue; }
            try {
                ghidra.program.model.data.DataUtilities.createData(currentProgram, a, t, t.getLength(), ghidra.program.model.data.DataUtilities.ClearDataMode.CLEAR_ALL_UNDEFINED_CONFLICT_DATA);
                count("data_typed");
            } catch (Exception ex) {
                count("data_type_failed");
                log("data: type failed", a.getOffset(), t.getName(), full, ex.getMessage());
            }
        }
    }

    // a declared type: a primitive, a pointer (to a structure of that name when the program has exactly one), an array
    private DataType dataType(String decl, DataTypeManager dtm) {
        String s = decl.replaceAll("\\b(const|volatile|struct|class|enum|static|extern|inline|constexpr)\\b", " ").replaceAll("\\s+", " ").trim();
        int count = 1;
        java.util.regex.Matcher am = java.util.regex.Pattern.compile("\\[(\\d+|0x[0-9a-fA-F]+)\\]$").matcher(s);
        while (am.find()) {
            count *= Long.decode(am.group(1)).intValue();
            s = s.substring(0, am.start()).trim();
            am = java.util.regex.Pattern.compile("\\[(\\d+|0x[0-9a-fA-F]+)\\]$").matcher(s);
        }
        if (s.contains("[")) return null;
        int stars = 0;
        while (s.endsWith("*")) { stars++; s = s.substring(0, s.length() - 1).trim(); }
        String last = s.contains("::") ? s.substring(s.lastIndexOf("::") + 2) : s;
        DataType base = PRIM.get(s);
        if (base == null) {
            List<DataType> found = new ArrayList<>();
            dtm.findDataTypes(last, found);
            List<DataType> structs = found.stream().filter(x -> x instanceof Structure st && st.getNumDefinedComponents() > 0).toList();
            if (structs.size() == 1) base = structs.get(0);
        }
        DataType t;
        if (stars > 0) {
            t = base == null ? PointerDataType.dataType : new PointerDataType(base, 4, dtm);
            for (int i = 1; i < stars; i++) t = new PointerDataType(t, 4, dtm);
        } else t = base;
        if (t == null || t.getLength() <= 0) return null;
        return count == 1 ? t : new ArrayDataType(t, count, t.getLength(), dtm);
    }

    private GhidraClass classOf(String name) {
        for (GhidraClass gc : iterable(currentProgram.getSymbolTable().getClassNamespaces()))
            if (gc.getName().equals(name) && gc.getParentNamespace().isGlobal()) return gc;
        return null;
    }

    private Structure emptyNamed(String name, DataTypeManager dtm) { // a placeholder structure (no member yet) of that name
        List<DataType> found = new ArrayList<>();
        dtm.findDataTypes(name, found);
        for (DataType t : found)
            if (t instanceof Structure st && st.getNumDefinedComponents() == 0 && st.getCategoryPath().getPath().equals("/Demangler")) return st;
        return null;
    }

    // the demangler's placeholder an earlier run filled with an SDK layout: found again, so a second run rebuilds it rather
    // than adding a twin under /FLvibed/sdk (5 Dec 2026: IEngine, Matrix ... twice)
    private Structure sdkFilled(String name, DataTypeManager dtm) {
        List<DataType> found = new ArrayList<>();
        dtm.findDataTypes(name, found);
        for (DataType t : found)
            if (t instanceof Structure st && st.getCategoryPath().getPath().equals("/Demangler") && st.getDescription() != null
                    && st.getDescription().startsWith("FLvibed map: SDK")) return st;
        return null;
    }

    // A Decomp method (not "static") in class `ns` whose code takes ECX as an input gets __thiscall in that class, so the
    // decompiler types `this` with the class's structure. A prototype nobody set (signature source DEFAULT) only changes its
    // calling convention (the decompiler still finds the other parameters); one that has a single ECX parameter (Ghidra's
    // __fastcall guess) loses it to the automatic `this`. Anything else is left alone.
    private void thisCall(Function f, Row decomp, String ns) throws Exception {
        if (ns == null || decomp.note.equals("static") || f.getCallingConventionName().equals("__thiscall")) return;
        boolean ecxParam = f.getCallingConventionName().equals("__fastcall") && f.getParameterCount() == 1
                && f.getParameter(0).isRegisterVariable() && f.getParameter(0).getRegister().getName().equals("ECX");
        boolean open = f.getSignatureSource() == SourceType.DEFAULT && ecxIsInput(f);
        if (!ecxParam && !open) return;
        Namespace n = f.getParentNamespace();
        if (!(n instanceof GhidraClass)) {
            n = NamespaceUtils.convertNamespaceToClass(n);
            f.setParentNamespace(n);
        }
        if (ecxParam) {
            f.updateFunction("__thiscall", null, new ArrayList<Variable>(), Function.FunctionUpdateType.DYNAMIC_STORAGE_ALL_PARAMS, true, SourceType.IMPORTED);
            count("thiscall_from_fastcall");
        } else {
            f.setCallingConvention("__thiscall");
            count("thiscall_from_ecx_use");
        }
    }

    // whether the function reads ECX before writing it (straight-line from the entry, up to the first call / return / jump)
    private boolean ecxIsInput(Function f) {
        Instruction ins = getInstructionAt(f.getEntryPoint());
        for (int i = 0; ins != null && i < 64; i++, ins = ins.getNext()) {
            if (!f.getBody().contains(ins.getAddress())) return false;
            // "push ecx" saves it or reserves a local (MSVC 6 cdecl code does that): no evidence either way
            if (ins.getMnemonicString().equals("PUSH")) continue;
            for (Object o : ins.getInputObjects())
                if (o instanceof ghidra.program.model.lang.Register r && r.getBaseRegister().getName().equals("ECX")) {
                    // "xor ecx, ecx" reads ECX only formally
                    if (ins.getMnemonicString().equals("XOR") && ins.getNumOperands() == 2 && ins.getDefaultOperandRepresentation(0).equals(ins.getDefaultOperandRepresentation(1))) return false;
                    return true;
                }
            for (Object o : ins.getResultObjects())
                if (o instanceof ghidra.program.model.lang.Register r && r.getBaseRegister().getName().equals("ECX")) return false;
            if (ins.getFlowType().isCall() || ins.getFlowType().isTerminal() || ins.getFlowType().isJump()) return false;
        }
        return false;
    }

    private static final Map<String, DataType> PRIM = new HashMap<>();
    static {
        for (String s : new String[] {"char", "signed char", "int8_t"}) PRIM.put(s, CharDataType.dataType);
        for (String s : new String[] {"unsigned char", "uint8_t", "BYTE"}) PRIM.put(s, ByteDataType.dataType);
        PRIM.put("bool", BooleanDataType.dataType);
        for (String s : new String[] {"short", "int16_t"}) PRIM.put(s, ShortDataType.dataType);
        for (String s : new String[] {"unsigned short", "uint16_t", "WORD"}) PRIM.put(s, UnsignedShortDataType.dataType);
        PRIM.put("wchar_t", WideChar16DataType.dataType);
        for (String s : new String[] {"int", "long", "int32_t", "BOOL", "LONG", "HRESULT", "intptr_t"}) PRIM.put(s, IntegerDataType.dataType);
        for (String s : new String[] {"unsigned", "unsigned int", "unsigned long", "uint32_t", "DWORD", "UINT", "ULONG", "uintptr_t", "size_t"})
            PRIM.put(s, UnsignedIntegerDataType.dataType);
        PRIM.put("float", FloatDataType.dataType);
        PRIM.put("double", DoubleDataType.dataType);
        for (String s : new String[] {"int64_t", "__int64", "long long"}) PRIM.put(s, LongLongDataType.dataType);
        for (String s : new String[] {"uint64_t", "unsigned __int64", "unsigned long long"}) PRIM.put(s, UnsignedLongLongDataType.dataType);
        PRIM.put("void", VoidDataType.dataType);
    }

    private static final CategoryPath CAT = new CategoryPath("/FLvibed/decomp");

    private DataType resolveType(String t, Map<String, Layout> layouts, Map<String, Structure> built, DataTypeManager dtm, Set<String> busy)
            throws Exception {
        String s = t.replaceAll("\\b(const|volatile|struct|class|enum)\\b", " ").replaceAll("\\s+", " ").trim();
        int stars = 0;
        while (s.endsWith("*")) {
            stars++;
            s = s.substring(0, s.length() - 1).trim();
        }
        String last = s.contains("::") ? s.substring(s.lastIndexOf("::") + 2) : s;
        DataType base = PRIM.get(s);
        if (base == null && layouts.containsKey(last)) {
            if (stars > 0 && busy.contains(last)) base = placeholder(last, dtm); // a pointer back into a struct being built
            else base = build(last, layouts, built, dtm, busy);
        }
        if (stars == 0) return base;
        DataType p = base == null ? PointerDataType.dataType : new PointerDataType(base, 4, dtm);
        for (int i = 1; i < stars; i++) p = new PointerDataType(p, 4, dtm);
        return p;
    }

    private Structure placeholder(String name, DataTypeManager dtm) {
        DataType have = dtm.getDataType(CAT, name);
        if (have instanceof Structure st) return st;
        return (Structure) dtm.addDataType(new StructureDataType(CAT, name, 0, dtm), DataTypeConflictHandler.KEEP_HANDLER);
    }

    private Structure build(String name, Map<String, Layout> layouts, Map<String, Structure> built, DataTypeManager dtm, Set<String> busy)
            throws Exception {
        if (built.containsKey(name)) return built.get(name);
        Layout l = layouts.get(name);
        if (l == null || !busy.add(name)) return null;
        Structure base = l.base.isEmpty() ? null : build(l.base, layouts, built, dtm, busy);
        long end = 0;
        for (Member m : l.members) { // a member's end: a primitive's or a pointer's size times its count, else one byte
            String t = m.type.replaceAll("\\b(const|volatile|struct|class|enum)\\b", " ").replaceAll("\\s+", " ").trim();
            int one = t.endsWith("*") ? 4 : PRIM.containsKey(t) && PRIM.get(t).getLength() > 0 ? PRIM.get(t).getLength() : 1;
            long n = 1;
            try {
                if (!m.count.isEmpty()) n = Long.decode(m.count);
            } catch (NumberFormatException ex) {
                n = 1;
            }
            end = Math.max(end, m.off + one * n);
        }
        long size = Math.max(l.size > 0 ? l.size : 0, Math.max(end, base == null ? 0 : base.getLength()));
        // the target: the class's own structure when the program has the class, else an empty structure of that name the
        // demangler made (the exports' prototypes point at it), else /FLvibed/decomp/<name>
        GhidraClass gc = classOf(name);
        Structure target = gc != null ? VariableUtilities.findOrCreateClassStruct(gc, dtm) : emptyNamed(name, dtm);
        if (target == null) target = placeholder(name, dtm);
        String desc = target.getDescription();
        if (target.getNumDefinedComponents() > 1 && (desc == null || !desc.startsWith("FLvibed map: Freelancer-Decomp"))) {
            count("layout_kept_existing");
            log("layout: existing structure kept", 0, target.getPathName(), name, l.where);
            built.put(name, target);
            busy.remove(name);
            return target;
        }
        StructureDataType s = new StructureDataType(target.getCategoryPath(), name, (int) size, dtm);
        if (base != null)
            for (DataTypeComponent c : base.getDefinedComponents())
                if (c.getOffset() + c.getLength() <= size)
                    s.replaceAtOffset(c.getOffset(), c.getDataType(), c.getLength(), c.getFieldName(), c.getComment());
        List<Member> ms = l.members;
        for (int i = 0; i < ms.size(); i++) {
            Member m = ms.get(i);
            long next = i + 1 < ms.size() ? ms.get(i + 1).off : size;
            long gap = Math.max(1, next - m.off);
            DataType t = resolveType(m.type, layouts, built, dtm, busy);
            int n = 1;
            if (!m.count.isEmpty()) {
                try {
                    n = (int) (long) Long.decode(m.count);
                } catch (NumberFormatException ex) {
                    n = -1;
                }
            }
            DataType put;
            if (t != null && t.getLength() > 0 && n > 0 && (long) t.getLength() * n <= gap)
                put = n == 1 ? t : new ArrayDataType(t, n, t.getLength(), dtm);
            else put = new ArrayDataType(Undefined1DataType.dataType, (int) gap, 1, dtm);
            if (m.off + put.getLength() > s.getLength()) s.growStructure((int) (m.off + put.getLength() - s.getLength()));
            s.replaceAtOffset((int) m.off, put, put.getLength(), m.name, m.type + " (" + m.where + ")");
        }
        s.setDescription("FLvibed map: Freelancer-Decomp retail offsets, " + l.where);
        target.replaceWith(s);
        built.put(name, target);
        busy.remove(name);
        count("layout_applied");
        return target;
    }

    private static <T> Iterable<T> iterable(Iterator<T> it) {
        return () -> it;
    }
}
