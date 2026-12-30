#!/usr/bin/env python3
# SPDX-License-Identifier: 0BSD
"""Writes the headers in vulkan/ and the loader's calls.c and calls.h.

What they contain is what Vulkan's specification says about the interface: names,
numbers, and the order and types of members and parameters. It's read from the
specification's list in XML, which isn't kept here:

    curl -O https://raw.githubusercontent.com/KhronosGroup/Vulkan-Docs/main/xml/vk.xml
    python3 make-vulkan.py vk.xml
"""
import re
import sys
import xml.etree.ElementTree as ElementTree

LICENSE = "/* SPDX-License-Identifier: 0BSD */\n"
MADE = "/* Written by make-vulkan.py. Change that instead. */\n"
# The systems whose windows have a header here
PLATFORMS = {"wayland": "WAYLAND_KHR", "xcb": "XCB_KHR", "xlib": "XLIB_KHR",
             "xlib_xrandr": "XLIB_XRANDR_EXT"}
# These calls are written by hand in loader.c.
BY_HAND = set("""
vkCreateInstance vkDestroyInstance vkEnumerateInstanceVersion
vkEnumerateInstanceExtensionProperties vkEnumerateInstanceLayerProperties
vkEnumerateDeviceLayerProperties vkEnumerateDeviceExtensionProperties
vkEnumeratePhysicalDevices vkEnumeratePhysicalDeviceGroups
vkGetInstanceProcAddr vkGetDeviceProcAddr vkCreateDevice vkDestroyDevice
vkGetDeviceQueue vkGetDeviceQueue2 vkAllocateCommandBuffers
vkCreateExternalComputeQueueNV
vkDestroySurfaceKHR vkCreateSwapchainKHR vkCreateSharedSwapchainsKHR
vkGetDeviceGroupSurfacePresentModesKHR vkGetPhysicalDeviceSurfaceSupportKHR
vkGetPhysicalDeviceSurfaceCapabilitiesKHR vkGetPhysicalDeviceSurfaceFormatsKHR
vkGetPhysicalDeviceSurfacePresentModesKHR
vkGetPhysicalDeviceSurfaceCapabilities2EXT
vkGetPhysicalDevicePresentRectanglesKHR
vkGetPhysicalDeviceSurfaceCapabilities2KHR vkGetPhysicalDeviceSurfaceFormats2KHR
vkCreateDebugReportCallbackEXT vkDestroyDebugReportCallbackEXT
vkDebugReportMessageEXT vkCreateDebugUtilsMessengerEXT
vkDestroyDebugUtilsMessengerEXT vkSubmitDebugUtilsMessageEXT
vkSetDebugUtilsObjectNameEXT vkSetDebugUtilsObjectTagEXT
vkDebugMarkerSetObjectNameEXT vkDebugMarkerSetObjectTagEXT
vkGetPhysicalDeviceToolProperties
""".split())
SURFACES = ["vkCreateWaylandSurfaceKHR", "vkCreateXcbSurfaceKHR",
            "vkCreateXlibSurfaceKHR", "vkCreateHeadlessSurfaceEXT",
            "vkCreateDisplayPlaneSurfaceKHR"]
# Programs may link with these and those of Vulkan's versions. All others they
# have to ask for by name.
SHOWN = {"VK_KHR_surface", "VK_KHR_swapchain", "VK_KHR_display",
         "VK_KHR_display_swapchain", "VK_KHR_get_surface_capabilities2",
         "VK_KHR_get_display_properties2", "VK_EXT_headless_surface",
         "VK_KHR_wayland_surface", "VK_KHR_xcb_surface", "VK_KHR_xlib_surface"}
C_TYPES = {"void", "char", "float", "double", "int8_t", "uint8_t", "int16_t",
           "uint16_t", "int32_t", "uint32_t", "int64_t", "uint64_t", "size_t",
           "int"}
WINDOW_TYPES = {"wl_display", "wl_surface", "xcb_connection_t", "xcb_window_t",
                "xcb_visualid_t", "Display", "Window", "VisualID", "RROutput"}


def for_us(e):
    return "vulkan" in e.get("api", "vulkan").split(",")


def text(e):
    """What's declared, without comments and with single blanks"""
    s = e.text or ""
    for part in e:
        if part.tag != "comment":
            s += text(part)
        s += part.tail or ""
    s = re.sub(r"\s+", " ", s).strip()
    return re.sub(r" ?(\*+) ?", r"\1 ", s).replace("* const", "* const")


def name_of(e):
    return e.get("name") or e.findtext("name") or e.findtext("proto/name")


class Registry:
    def __init__(self, path):
        root = ElementTree.parse(path).getroot()
        self.types, self.commands, self.values = {}, {}, {}
        self.consts = {}
        self.enums = {}         # name: [(name, value)], in order
        self.wide = set()       # those that have 64 bits
        for t in root.find("types"):
            if t.tag == "type" and for_us(t) and name_of(t):
                self.types[name_of(t)] = t
        for c in root.find("commands"):
            if for_us(c):
                self.commands[name_of(c)] = c
        for block in root.findall("enums"):
            if block.get("type") == "constants":
                for e in block.findall("enum"):
                    self.consts[e.get("name")] = e.get("value") or e.get("alias")
                continue
            name = block.get("name")
            self.enums[name] = []
            if block.get("bitwidth") == "64":
                self.wide.add(name)
            for e in block.findall("enum"):
                if for_us(e):
                    self.add(name, e, None)
        self.sections = []      # (name, platform, types, commands, macros)
        done = set()
        for f in root.findall("feature"):
            if for_us(f):
                self.section(f, None, done)
        extensions = [x for x in root.findall("extensions/extension")
                      if "vulkan" in x.get("supported").split(",")
                      and x.get("platform") in (None, *PLATFORMS)
                      and x.get("provisional") != "true"]
        # The coding of video needs another set of headers.
        self.skipped = [x.get("name") for x in extensions
                        if "video" in x.get("name").lower()]
        for x in sorted(extensions, key=lambda x: int(x.get("number"))):
            if x.get("name") not in self.skipped:
                self.section(x, x.get("platform"), done)

    def add(self, enum, e, number):
        """One more value of an enum"""
        name = e.get("name")
        if e.get("alias"):
            value = e.get("alias")
        elif e.get("bitpos"):
            bit = 1 << int(e.get("bitpos"))
            value = f"0x{bit:x}ULL" if enum in self.wide else f"0x{bit:08x}"
        elif e.get("offset"):
            number = int(e.get("extnumber") or number)
            value = str(1000000000 + (number - 1) * 1000 + int(e.get("offset")))
            if e.get("dir") == "-":
                value = "-" + value
        else:
            value = e.get("value")
            if enum in self.wide:
                value += "ULL"
        values = self.enums.setdefault(enum, [])
        if name not in (n for n, _ in values):
            values.append((name, value))

    def section(self, f, platform, done):
        types, commands, macros = [], [], []
        for need in f.findall("require"):
            if not for_us(need) or "video" in need.get("depends", "").lower():
                continue
            for e in need:
                name = e.get("name")
                if e.tag == "enum" and for_us(e):
                    if e.get("extends"):
                        self.add(e.get("extends"), e, f.get("number"))
                    elif e.get("value") and e.get("name") not in self.consts:
                        macros.append((name, e.get("value")))
                elif e.tag == "type" and name not in done:
                    done.add(name)
                    types.append(name)
                elif e.tag == "command" and name not in done:
                    done.add(name)
                    commands.append(name)
        self.sections.append((f.get("name"), platform, types, commands, macros))

    def params(self, name):
        c = self.commands[self.origin(name)]
        return [p for p in c.findall("param") if for_us(p)]

    def origin(self, name):
        while self.commands[name].get("alias"):
            name = self.commands[name].get("alias")
        return name

    def returns(self, name):
        return text(self.commands[self.origin(name)].find("proto")).rsplit(
            " ", 1)[0].strip()

    def needs(self, name):
        """The types that have to be complete before this one"""
        t = self.types[name]
        if t.get("category") not in ("struct", "union") or t.get("alias"):
            return []
        found = []
        for m in t.findall("member"):
            if for_us(m) and "*" not in text(m):
                found.append(m.findtext("type"))
        return found


def wrap(line, indent="    "):
    """Lines of up to 80 columns"""
    rows = []
    while len(line.expandtabs()) > 80 and " " in line[8:80]:
        at = line.rindex(" ", 8, 80)
        rows.append(line[:at])
        line = indent + line[at + 1:]
    return "\n".join(rows + [line])


def largest(name):
    """VkPresentModeKHR has a VK_PRESENT_MODE_MAX_ENUM_KHR. It makes sure that
    every compiler gives it 32 bits."""
    ending = re.search(r"[A-Z]{2,}$", name)
    ending = ending.group() if ending else ""
    base = name[:-len(ending)] if ending else name
    base = re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", base)
    base = re.sub(r"([A-Za-z])(\d+)(?=_|$)", r"\1_\2", base).upper()
    return base + "_MAX_ENUM" + ("_" + ending if ending else "")


def in_order(values):
    """Other names for a value come after it."""
    done, rest = [], []
    for n, v in values:
        (rest if v.startswith("VK_") else done).append((n, v))
    known = {n for n, _ in done}
    while rest:
        now = [x for x in rest if x[1] in known]
        if not now:         # it belongs to something that's left out
            break
        done += now
        known |= {n for n, _ in now}
        rest = [x for x in rest if x not in now]
    return done


def write_type(reg, name, out):
    t = reg.types[name]
    kind, alias = t.get("category"), t.get("alias")
    if kind in ("struct", "union"):
        if alias:
            return
        out.append(f"{kind} {name} {{")
        for m in t.findall("member"):
            if for_us(m):
                out.append(wrap("\t" + text(m) + ";", "\t    "))
        out.append("};")


def write_names(reg, names, out):
    """What can be used before it's complete: handles, numbers, pointers"""
    for name in names:
        t = reg.types[name]
        kind, alias = t.get("category"), t.get("alias")
        if kind == "basetype":
            out.append(text(t))
        elif kind == "handle" and not alias:
            out.append(f"{t.findtext('type')}({name})")
        elif kind in ("struct", "union") and not alias:
            out.append(f"typedef {kind} {name} {name};")
    for name in names:
        t = reg.types[name]
        kind, alias = t.get("category"), t.get("alias")
        if kind == "enum" and not alias:
            values = in_order(reg.enums.get(name, []))
            if name in reg.wide:
                out.append(f"typedef VkFlags64 {name};")
                out += [wrap(f"static const {name} {n} = {v};")
                        for n, v in values]
                continue
            out.append(f"typedef enum {name} {{")
            out += [wrap(f"\t{n} = {v},", "\t    ") for n, v in values]
            out.append(f"\t{largest(name)} = 0x7fffffff")
            out.append(f"}} {name};")
    for name in names:
        t = reg.types[name]
        kind, alias = t.get("category"), t.get("alias")
        if kind == "bitmask" and not alias:
            out.append(f"typedef {t.findtext('type')} {name};")
    for name in names:
        t = reg.types[name]
        if t.get("alias"):
            out.append(f"typedef {t.get('alias')} {name};")
    for name in names:
        t = reg.types[name]
        if t.get("category") == "funcpointer":
            r = text(t.find("proto")).replace(name, "").strip()
            p = ", ".join(text(p) for p in t.findall("param")) or "void"
            out.append(wrap(f"typedef {r} (VKAPI_PTR *{name})({p});"))


def write_header(reg, platform, path):
    out = []
    sections = [s for s in reg.sections if s[1] == platform]
    names = [n for s in sections for n in s[2]]
    seen = set(names)
    # What they use but don't list
    todo = list(names)
    for s in sections:
        for c in s[3]:
            todo += [p.findtext("type") for p in reg.params(c)]
    core = set() if platform is None else {
        n for s in reg.sections if s[1] is None for n in s[2]}
    while todo:
        name = todo.pop()
        t = reg.types.get(name)
        if name in core or t is None or name in C_TYPES | WINDOW_TYPES:
            continue
        if name not in seen:
            seen.add(name)
            names.append(name)
        more = [x.text for x in t.iter("type") if x is not t]
        more += [t.get(k) for k in ("alias", "requires", "bitvalues")
                 if t.get(k)]
        todo += [x for x in more if x not in seen]
    names = [n for n in names if reg.types[n].get("category") in
             ("basetype", "handle", "enum", "bitmask", "funcpointer", "struct",
              "union")]
    for n in names:
        if n.startswith("StdVideo") or "Video" in n:
            sys.exit(f"{n} needs the headers for video")
    if platform is None:
        for n, v in reg.consts.items():
            v = v.strip("()")
            v = f"({v})" if v.startswith("~") else v
            out.append(f"#define {n} {v}")
        number = reg.types["VK_HEADER_VERSION"].find("name").tail.strip()
        out.append(f"#define VK_HEADER_VERSION {number}")
        out.append("#define VK_HEADER_VERSION_COMPLETE \\\n"
                   "\tVK_MAKE_API_VERSION(0, 1, 4, VK_HEADER_VERSION)")
        out.append("")
    basic = [n for n in names if reg.types[n].get("category") == "basetype"]
    write_names(reg, basic + [n for n in names if n not in basic], out)
    out.append("")
    done = set()

    def complete(name):
        if name in done or name not in seen:
            return
        done.add(name)
        t = reg.types[name]
        if t.get("alias"):
            complete(t.get("alias"))
        for n in reg.needs(name):
            if n in reg.types:
                complete(n)
        write_type(reg, name, out)
    for n in names:
        complete(n)
    for name, _, _, commands, macros in sections:
        out.append("")
        if name.startswith("VK_VERSION") or not re.match(
                r"VK_(BASE|COMPUTE|GRAPHICS)_", name):
            out.append(f"#define {name} 1")
        out += [f"#define {n} {v}" for n, v in macros]
        if not commands:
            continue
        for c in commands:
            p = ", ".join(text(p) for p in reg.params(c))
            out.append(wrap(f"typedef {reg.returns(c)} (VKAPI_PTR *PFN_{c})"
                            f"({p});"))
        out.append("#ifndef VK_NO_PROTOTYPES")
        for c in commands:
            p = ", ".join(text(p) for p in reg.params(c))
            out.append(wrap(f"VKAPI_ATTR {reg.returns(c)} VKAPI_CALL {c}({p});"
                            ))
        out.append("#endif")
    guard = "VULKAN_" + (platform or "core").upper() + "_H_"
    start = [LICENSE + MADE + f"#ifndef {guard}", f"#define {guard} 1"]
    if platform is None:
        start += ['#include "vk_platform.h"', "", VERSIONS]
    start += ["", '#ifdef __cplusplus\nextern "C" {\n#endif', ""]
    end = ["", "#ifdef __cplusplus\n}\n#endif", "", "#endif", ""]
    with open(path, "w") as f:
        f.write("\n".join(start + out + end))


VERSIONS = """\
/* A version is a number with four parts, of 3, 7, 10 and 12 bits. */
#define VK_MAKE_API_VERSION(variant, major, minor, patch) \\
	((uint32_t)(variant) << 29 | (uint32_t)(major) << 22 | \\
	    (uint32_t)(minor) << 12 | (uint32_t)(patch))
#define VK_API_VERSION_VARIANT(version) ((uint32_t)(version) >> 29)
#define VK_API_VERSION_MAJOR(version) ((uint32_t)(version) >> 22 & 0x7f)
#define VK_API_VERSION_MINOR(version) ((uint32_t)(version) >> 12 & 0x3ff)
#define VK_API_VERSION_PATCH(version) ((uint32_t)(version) & 0xfff)
#define VK_API_VERSION_1_0 VK_MAKE_API_VERSION(0, 1, 0, 0)
#define VK_API_VERSION_1_1 VK_MAKE_API_VERSION(0, 1, 1, 0)
#define VK_API_VERSION_1_2 VK_MAKE_API_VERSION(0, 1, 2, 0)
#define VK_API_VERSION_1_3 VK_MAKE_API_VERSION(0, 1, 3, 0)
#define VK_API_VERSION_1_4 VK_MAKE_API_VERSION(0, 1, 4, 0)
/* The older way, without the variant */
#define VK_MAKE_VERSION(major, minor, patch) \\
	((uint32_t)(major) << 22 | (uint32_t)(minor) << 12 | (uint32_t)(patch))
#define VK_VERSION_MAJOR(version) ((uint32_t)(version) >> 22)
#define VK_VERSION_MINOR(version) ((uint32_t)(version) >> 12 & 0x3ff)
#define VK_VERSION_PATCH(version) ((uint32_t)(version) & 0xfff)

/* Some handles point to something that the loader and the driver share. The
 * others are numbers, but where pointers have 64 bits they're pointers, too, so
 * that the compiler can tell them apart. */
#define VK_DEFINE_HANDLE(object) typedef struct object##_T *object;
#ifndef VK_USE_64_BIT_PTR_DEFINES
#if defined(__LP64__) || defined(_WIN64)
#define VK_USE_64_BIT_PTR_DEFINES 1
#else
#define VK_USE_64_BIT_PTR_DEFINES 0
#endif
#endif
#ifndef VK_DEFINE_NON_DISPATCHABLE_HANDLE
#if VK_USE_64_BIT_PTR_DEFINES
#define VK_DEFINE_NON_DISPATCHABLE_HANDLE(object) \\
	typedef struct object##_T *object;
#if defined(__cplusplus) && __cplusplus >= 201103L
#define VK_NULL_HANDLE nullptr
#else
#define VK_NULL_HANDLE ((void *)0)
#endif
#else
#define VK_DEFINE_NON_DISPATCHABLE_HANDLE(object) typedef uint64_t object;
#endif
#endif
#ifndef VK_NULL_HANDLE
#define VK_NULL_HANDLE 0
#endif"""


# What programs have isn't what drivers have of these, so whatever carries them
# needs care in loader.c. If the specification gets something new, it's told.
OURS = {"VkInstance", "VkPhysicalDevice", "VkSurfaceKHR"}
KNOWN = {"VkPhysicalDeviceGroupProperties", "VkDeviceGroupDeviceCreateInfo",
         "VkSwapchainCreateInfoKHR", "VkPhysicalDeviceSurfaceInfo2KHR"}


def check(reg, names):
    inside = {n for n, t in reg.types.items() if n in reg.kept
              for m in t.findall("member") if m.findtext("type") in OURS}
    if inside != KNOWN:
        sys.exit(f"these need a look: {inside ^ KNOWN}")
    for c in names:
        types = {p.findtext("type") for p in reg.params(c)[1:]}
        if types & (OURS | KNOWN) and reg.origin(c) not in BY_HAND | set(
                SURFACES):
            sys.exit(f"{c} has to be written by hand")


def write_calls(reg):
    """The loader's part: a function for every call, which finds the driver's"""
    names = sorted(c for s in reg.sections for c in s[3])
    extensions = {c: s[0] for s in reg.sections for c in s[3]}
    kinds = {}
    for c in names:
        first = reg.params(c)[0].findtext("type")
        kinds[c] = {"VkInstance": "INSTANCE", "VkPhysicalDevice": "PHYSICAL",
                    "VkDevice": "DEVICE", "VkQueue": "DEVICE",
                    "VkCommandBuffer": "DEVICE",
                    "VkExternalComputeQueueNV": "DEVICE"}.get(first, "GLOBAL")
        if kinds[c] == "INSTANCE" and reg.origin(c) not in BY_HAND | set(
                SURFACES):
            sys.exit(f"{c} has to be written by hand")
    kinds["vkGetInstanceProcAddr"] = "GLOBAL"
    check(reg, names)
    h = [LICENSE + MADE + "#ifndef CALLS_H\n#define CALLS_H\n",
         "/* A driver's functions, for each instance and for each device */"]
    for kind, of in (("driver_calls", ("INSTANCE", "PHYSICAL")),
                     ("device_calls", ("DEVICE",))):
        h.append(f"struct {kind} {{")
        h += [f"\tPFN_{c} {c[2:]};" for c in names if kinds[c] in of]
        h.append("};")
    out = [LICENSE + MADE, '#include "loader.h"\n']
    entries = []
    for c in names:
        base = reg.origin(c)
        ps = reg.params(c)
        args = [p.findtext("name") for p in ps]
        decl = ", ".join(text(p) for p in ps)
        kind, r = kinds[c], reg.returns(c)
        shown = extensions[c] in SHOWN or not extensions[c].startswith(
            tuple(f"VK_{x}_" for x in reg.vendors))
        mark = "SHOWN " if shown else ""
        give = "" if r == "void" else "return "
        if c in BY_HAND:
            here = c
        else:
            if base in BY_HAND:
                body = f"{give}{base}({', '.join(args)});"
            elif c in SURFACES:
                body = (f"return surface_create({args[0]}, {args[1]}, "
                        f"{args[2]}, {args[3]}, offsetof(struct driver_calls, "
                        f"{c[2:]}));")
            elif kind == "PHYSICAL":
                body = (f"{give}PHYSICAL({args[0]})->calls->{c[2:]}("
                        f"{', '.join([f'PHYSICAL({args[0]})->real'] + args[1:])}"
                        ");")
            else:
                body = (f"{give}DEVICE({args[0]})->{c[2:]}({', '.join(args)});")
            out.append(wrap(f"{mark}{r} VKAPI_CALL") + "\n" + wrap(
                f"{c}({decl})") + "\n{\n" + wrap("\t" + body, "\t    ")
                + "\n}\n")
            here = c
        table = {"INSTANCE": "driver_calls", "PHYSICAL": "driver_calls",
                 "DEVICE": "device_calls"}.get(kind)
        place = f"offsetof(struct {table}, {c[2:]})" if table else "0"
        entries.append((c, kind, place, here, base))
    out.append("const struct call calls[] = {")
    for i, (c, kind, place, here, base) in enumerate(entries):
        # Another name for the same, which older drivers may only have
        same = [j for j, e in enumerate(entries) if e[4] == base]
        following = same[(same.index(i) + 1) % len(same)]
        own = "true" if base in BY_HAND else "false"
        out.append(wrap(f'\t{{ "{c}", {kind}, {place}, '
                        f"(PFN_vkVoidFunction){here}, "
                        f"{following}, {own} }},", "\t    "))
    out.append("};\nconst int ncalls = sizeof(calls) / sizeof(*calls);\n")
    # Only what's known here can be asked for.
    out.append("const char *const instance_extensions[] = {")
    out += [f'\t"{n}",' for n in reg.instance_extensions]
    out.append("\tNULL\n};")
    # A list for vkCreateDevice sometimes has to be copied.
    out.append("const struct part_size part_sizes[] = {")
    for name, t in reg.types.items():
        if (name in reg.kept and not t.get("alias") and "VkDeviceCreateInfo" in
                t.get("structextends", "").split(",")):
            kind = next(m.get("values") for m in t.findall("member")
                        if m.findtext("name") == "sType")
            out.append(wrap(f"\t{{ {kind}, sizeof({name}) }},", "\t    "))
    out.append("\t{ 0, 0 }\n};")
    h.append("\n#endif")
    with open("calls.h", "w") as f:
        f.write("\n".join(h) + "\n")
    with open("calls.c", "w") as f:
        f.write("\n".join(out) + "\n")


def main():
    reg = Registry(sys.argv[1])
    reg.vendors = {s[0].split("_")[1] for s in reg.sections} - {
        "BASE", "COMPUTE", "GRAPHICS", "VERSION"}
    kept = {s[0] for s in reg.sections}
    root = ElementTree.parse(sys.argv[1]).getroot()
    reg.instance_extensions = sorted(
        x.get("name") for x in root.findall("extensions/extension")
        if x.get("name") in kept and x.get("type") == "instance")
    write_header(reg, None, "vulkan/vulkan_core.h")
    for platform in PLATFORMS:
        write_header(reg, platform, f"vulkan/vulkan_{platform}.h")
    reg.kept = {n for s in reg.sections for n in s[2]}
    write_calls(reg)
    print(len(kept), "parts,", sum(len(s[3]) for s in reg.sections), "calls;",
          "without:", " ".join(reg.skipped))


main()
