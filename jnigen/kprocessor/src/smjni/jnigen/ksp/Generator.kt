/*
 Copyright 2014 Smartsheet Inc.
 Copyright 2019 SmJNI Contributors

 Licensed under the Apache License, Version 2.0 (the "License");
 you may not use this file except in compliance with the License.
 You may obtain a copy of the License at

     http://www.apache.org/licenses/LICENSE-2.0

 Unless required by applicable law or agreed to in writing, software
 distributed under the License is distributed on an "AS IS" BASIS,
 WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 See the License for the specific language governing permissions and
 limitations under the License.
*/

package smjni.jnigen.ksp

import com.google.devtools.ksp.KspExperimental
import com.google.devtools.ksp.processing.Dependencies
import smjni.jnigen.ksp.ClassContent.*
import java.io.File
import java.io.FileWriter
import java.nio.file.Files
import java.nio.file.Paths
import java.nio.file.StandardCopyOption
import java.security.DigestInputStream
import java.security.MessageDigest
import java.util.*
import java.util.stream.Collectors
import kotlin.io.path.Path
import kotlin.io.path.isDirectory


@KspExperimental
internal class Generator(private val context: Context) {

    internal fun generate() {

        generateTypeHeader()

        val allHeaders = ArrayList<String>()
        for (header in context.typeMap.classHeaders.sorted()) {
            if (generateClassHeader(header))
                allHeaders.add(header)
        }

        generateAllClassesHeader(allHeaders)
        generateOutputsList(allHeaders)

        context.codeGenerator.createNewFile(Dependencies.ALL_FILES,
            "", "JniGen", extensionName = "txt").close()
    }

    private fun generateTypeHeader() {

        val generated = generateFile("${context.destPath}/${context.headerName}") { typeHeader ->

            val guardName = "HEADER_${makeGuardName(context.headerName)}_INCLUDED"
            typeHeader.write("#ifndef $guardName\n")
            typeHeader.write("#define $guardName\n\n\n")
            typeHeader.write("//THIS FILE IS AUTO-GENERATED. DO NOT EDIT\n\n")
            typeHeader.write("#include <smjni/smjni.h>\n\n")

            val prefix: String
            if (context.cppNamespace != "") {
                typeHeader.write("namespace ${context.cppNamespace}\n{\n")
                prefix = "    "
            } else {
                prefix = ""
            }

            val exposedClasses = context.typeMap.exposedClasses.values.toTypedArray().sortedBy { it.cppName }

            for (classContent in exposedClasses) {
                typeHeader.write("${prefix}DEFINE_JAVA_TYPE(${classContent.cppName},  \"${classContent.javaName}\")\n")
            }
            typeHeader.write("\n")

            for (arrayType in context.typeMap.exposedArrays.toTypedArray().sorted())
                typeHeader.write("${prefix}DEFINE_ARRAY_JAVA_TYPE($arrayType)\n")
            typeHeader.write("\n")

            for (classContent in exposedClasses)
                for (item in classContent.convertsTo.sorted())
                    typeHeader.write("${prefix}DEFINE_JAVA_BASE_DERIVED(${context.typeMap.nativeNameOf(item)}, ${classContent.cppName})\n")

            if (context.cppNamespace != "") {
                typeHeader.write("}\n")
            }

            typeHeader.write("\n#endif\n")
        }

        context.print("JNIGen: Generating ${context.headerName}:" +
            if (generated)
                "  written"
            else
                "  up-to-date"
        )
    }

    private fun generateClassHeader(header: String) : Boolean {

        if (context.typeMap.classesInHeader(header).find{ it.javaEntities.isNotEmpty() || it.nativeMethods.isNotEmpty() } == null)
            return false

        val generated = generateFile("${context.destPath}/$header") { classHeader ->

            val guardName = "HEADER_${makeGuardName(header)}_INCLUDED"
            classHeader.write("#ifndef $guardName\n")
            classHeader.write("#define $guardName\n\n\n")
            classHeader.write("//THIS FILE IS AUTO-GENERATED. DO NOT EDIT\n\n")
            classHeader.write("#include \"${context.headerName}\"\n\n")

            val prefix: String
            if (context.cppNamespace != "") {
                classHeader.write("namespace ${context.cppNamespace}\n{\n")
                prefix = "    "
            } else {
                prefix = ""
            }

            context.typeMap.classesInHeader(header).sortedBy { it.cppName }.forEach { classContent ->
                if (classContent.javaEntities.isNotEmpty() || classContent.nativeMethods.isNotEmpty())
                    generateClassDef(classHeader, classContent, prefix)
            }

            if (context.cppNamespace != "") {
                classHeader.write("}\n")
            }

            classHeader.write("#endif\n")
        }

        context.print("JNIGen: Generating $header:" +
            if (generated)
                "  written"
            else
                "  up-to-date"
        )

        return true
    }

    private fun generateClassDef(classHeader: FileWriter, content: ClassContent, prefix: String)  {

        classHeader.write("${prefix}class ${content.cppClassName} : public smjni::java_runtime::simple_java_class<${content.cppName}>\n" +
                "${prefix}{\n" +
                "${prefix}public:\n" +
                "${prefix}    ${content.cppClassName}(JNIEnv * env);\n\n")

        if (content.nativeMethods.isNotEmpty())
            classHeader.write("${prefix}    void register_methods(JNIEnv * env) const;\n\n")

        generateJavaEntityAccessors(content.javaEntities, classHeader, prefix)

        classHeader.write("${prefix}private:\n")
        generateNativeMethodDeclarations(content.nativeMethods, classHeader, prefix)
        generateJavaEntityFields(content.javaEntities, classHeader, prefix)

        classHeader.write("${prefix}};\n\n\n")

        generateConstructorImplementation(content, classHeader, prefix)

        generateRegistrationMethodImplementation(content, classHeader, prefix)
    }

    private fun generateJavaEntityAccessors(javaEntities: List<JavaEntity>, classHeader: FileWriter, prefix: String) {

        for(javaEntity in javaEntities) {

            val argNameTable = NameTable()
            val argNames = ArrayList<UniqueName>()
            argNames.add(argNameTable.allocateName("env"))
            if (javaEntity.allowNonVirt)
                argNameTable.allocateName("classForNonVirtualCall")
            javaEntity.argNames.mapTo(argNames) { argNameTable.allocateName(it) }

            when(javaEntity.type) {
                JavaEntityType.Method, JavaEntityType.StaticMethod, JavaEntityType.Constructor -> {
                    classHeader.write("${prefix}    ${javaEntity.returnType} ${javaEntity.name.colliding}(JNIEnv * env")
                    for (i in 0 until javaEntity.argTypes.size) {
                        classHeader.write(", ${javaEntity.argTypes[i]} ${argNames[i + 1]}")
                    }
                    val memberName = "m_${javaEntity.name}"
                    classHeader.write(") const\n${prefix}        { ")
                    if (javaEntity.returnType != "void")
                        classHeader.write("return ")
                    classHeader.write("$memberName(env")
                    if (javaEntity.type == JavaEntityType.StaticMethod ||  javaEntity.type == JavaEntityType.Constructor)
                        classHeader.write(", *this")
                    for (i in 0 until javaEntity.argTypes.size) {
                        classHeader.write(", ${argNames[i + 1]}")
                    }
                    classHeader.write("); }\n")

                    if (javaEntity.allowNonVirt) {
                        classHeader.write("${prefix}    template<typename ClassType> ${javaEntity.returnType} ${javaEntity.name}(JNIEnv * env")
                        classHeader.write(", ${javaEntity.argTypes[0]} ${argNames[1]}")
                        classHeader.write(", const java_class<ClassType> & classForNonVirtualCall")
                        for (i in 1 until javaEntity.argTypes.size) {
                            classHeader.write(", ${javaEntity.argTypes[i]} ${argNames[i + 1]}")
                        }
                        classHeader.write(") const\n${prefix}        { ")
                        if (javaEntity.returnType != "void")
                            classHeader.write("return ")
                        classHeader.write("$memberName.call_non_virtual(env")
                        classHeader.write(", ${argNames[1]}, classForNonVirtualCall")
                        for (i in 1 until javaEntity.argTypes.size) {
                            classHeader.write(", ${argNames[i + 1]}")
                        }
                        classHeader.write("); }\n")
                    }
                }
                JavaEntityType.Field, JavaEntityType.StaticField -> {

                    val memberName = "m_${javaEntity.name}"

                    val getter = "get_${javaEntity.name}"
                    classHeader.write("${prefix}    ${javaEntity.returnType} $getter(JNIEnv * env")
                    if (javaEntity.argTypes.size == 2) {
                        classHeader.write(", ${javaEntity.argTypes[0]} ${argNames[1]}")
                    }
                    classHeader.write(") const\n${prefix}        { return $memberName.get(env")
                    if (javaEntity.type == JavaEntityType.StaticField)
                        classHeader.write(", *this")
                    if (javaEntity.argTypes.size == 2) {
                        classHeader.write(", ${argNames[1]}")
                    }
                    classHeader.write("); }\n")

                    if (!javaEntity.isFinal) {
                        val setter = "set_${javaEntity.name}"
                        classHeader.write("${prefix}    void $setter(JNIEnv * env")
                        if (javaEntity.argTypes.size == 2) {
                            classHeader.write(", ${javaEntity.argTypes[0]} ${argNames[1]}")
                            classHeader.write(", ${javaEntity.argTypes[1]} value")
                        } else {
                            classHeader.write(", ${javaEntity.argTypes[0]} value")
                        }
                        classHeader.write(") const\n${prefix}        { $memberName.set(env")
                        if (javaEntity.type == JavaEntityType.StaticField)
                            classHeader.write(", *this")
                        if (javaEntity.argTypes.size == 2) {
                            classHeader.write(", ${argNames[1]}")
                        }
                        classHeader.write(", value); }\n")
                    }
                }
            }

        }
    }

    private fun generateJavaEntityFields(javaEntities: List<JavaEntity>, classHeader: FileWriter, prefix: String) {

        if (javaEntities.isNotEmpty()) {
            for (javaEntity in javaEntities) {

                when (javaEntity.type) {
                    JavaEntityType.Method -> classHeader.write("${prefix}    const smjni::java_method<")
                    JavaEntityType.StaticMethod -> classHeader.write("${prefix}    const smjni::java_static_method<")
                    JavaEntityType.Field -> classHeader.write("${prefix}    const smjni::java_field<")
                    JavaEntityType.StaticField -> classHeader.write("${prefix}    const smjni::java_static_field<")
                    JavaEntityType.Constructor -> classHeader.write("${prefix}    const smjni::java_constructor<")
                }
                classHeader.write(javaEntity.templateArguments.joinToString(separator = ", "))
                val memberName = "m_${javaEntity.name}"
                classHeader.write("> $memberName;\n")
            }
            classHeader.write("\n")
        }
    }

    private fun generateNativeMethodDeclarations(nativeMethods: List<NativeMethod>, classHeader: FileWriter, prefix: String) {

        if (nativeMethods.isNotEmpty()) {
            for (nativeMethod in nativeMethods) {

                classHeader.write("${prefix}    static ${nativeMethod.returnType} JNICALL ")
                classHeader.write("${nativeMethod.name}(")

                val argNameTable = NameTable()
                val args = nativeMethod.arguments.joinToString(separator = ", ", transform = { arg ->

                    when(val argName = arg.second) {
                        null -> arg.first
                        else -> "${arg.first} ${argNameTable.allocateName(argName)}"
                    }
                })
                classHeader.write("$args);\n")
            }
            classHeader.write("\n")
        }
    }

    private fun generateRegistrationMethodImplementation(content: ClassContent, classHeader: FileWriter, prefix: String) {

        if (content.nativeMethods.isNotEmpty()) {

            classHeader.write("${prefix}inline void ${content.cppClassName}::register_methods(JNIEnv * env) const\n")
            classHeader.write("${prefix}{\n")
            classHeader.write("${prefix}    register_natives(env, {\n")
            for(nativeMethod in content.nativeMethods) {

                val cppName = StringBuilder()
                if (nativeMethod.isNameNonUnique) {

                    cppName.append("(${nativeMethod.returnType} (JNICALL *)(")
                    nativeMethod.arguments.joinTo(buffer = cppName, separator = ", ", transform = { arg ->
                        arg.first
                    })
                    cppName.append("))")
                }
                cppName.append(nativeMethod.name)

                if (nativeMethod.isStatic) {
                    classHeader.write("${prefix}        bind_native(\"${nativeMethod.name}\", $cppName),\n")
                }
                else {
                    classHeader.write("${prefix}        bind_native(\"${nativeMethod.name}\", $cppName),\n")
                }
            }
            classHeader.write("${prefix}    });\n")
            classHeader.write("${prefix}}\n\n")
        }
    }

    private fun generateConstructorImplementation(content: ClassContent, classHeader: FileWriter, prefix: String) {

        classHeader.write("${prefix}inline ${content.cppClassName}::${content.cppClassName}(JNIEnv * env):\n")
        classHeader.write("${prefix}    simple_java_class(env)")

        for (javaEntity in content.javaEntities) {
            val memberName = "m_${javaEntity.name}"

            when (javaEntity.type) {
                JavaEntityType.Constructor ->
                    classHeader.write(",\n${prefix}    $memberName(env, *this)")
                else ->
                    classHeader.write(",\n${prefix}    $memberName(env, *this, \"${javaEntity.name.original}\")")
            }
        }
        classHeader.write("\n${prefix}{}\n\n")
    }

    private fun generateAllClassesHeader(headers: List<String>) {

        val generated = generateFile("${context.destPath}/${context.allHeaderName}") { allHeader ->

            val guardName = "HEADER_${makeGuardName(context.allHeaderName)}_INCLUDED"
            allHeader.write("#ifndef $guardName\n")
            allHeader.write("#define $guardName\n\n\n")
            allHeader.write("//THIS FILE IS AUTO-GENERATED. DO NOT EDIT\n\n")

            for (header in headers)
                allHeader.write("#include \"$header\"\n")

            allHeader.write("\n#define JNIGEN_ALL_GENERATED_CLASSES \\\n    ")

            val nsPrefix = if (context.cppNamespace != "") "::${context.cppNamespace}::" else ""
            allHeader.write(headers.joinToString(separator = ", \\\n    ") { header ->
                context.typeMap.classesInHeader(header)
                    .filter {it.hasCppClass }
                    .map { nsPrefix + it.cppClassName }
                    .sorted()
                    .joinToString(separator = ", \\\n    ")})

            allHeader.write("\n\n#endif\n")
        }

        context.print("JNIGen: Generating ${context.allHeaderName}:" +
            if (generated)
                "  written"
            else
                "  up-to-date"
        )
    }

    private fun generateOutputsList(headers: List<String>) {

        val generated = generateFile("${context.destPath}/${context.outputListName}") { outList ->

            outList.write("${context.headerName}\n")
            outList.write("${context.allHeaderName}\n")
            headers.forEach { outList.write("$it\n") }
        }

        if (context.ownDestPath) {

            val destDir = Path(context.destPath).normalize()
            val written = (listOf(context.outputListName, context.headerName, context.allHeaderName) + headers)
                .map { destDir.resolve(it).normalize() }.toSet()
            val stale = Files.walk(destDir).use { stream ->
                stream
                    .filter { !it.isDirectory() && !written.contains(it) }
                    .collect(Collectors.toList())
            }
            stale.forEach { Files.delete(it) }
        }

        context.print("JNIGen: Generating ${context.outputListName}:" +
            if (generated)
                "  written"
            else
                "  up-to-date"
        )
    }

    private fun generateFile(name: String, generator: (FileWriter) -> Unit): Boolean {

        val existing = File(name)
        val dir = existing.parentFile
        Files.createDirectories(Paths.get(dir.absolutePath))
        val temp = File.createTempFile("jnigen", null, dir)
        temp.deleteOnExit()
        try {

            FileWriter(temp).use {
                generator(it)
            }

            val existingDigest = digestFile(name)
            if (existingDigest != null) {
                val newDigest = digestFile(temp.absolutePath)
                if (newDigest!!.contentEquals(existingDigest)) {
                    return false
                }
                Files.delete(Paths.get(existing.absolutePath))
            }

            Files.move(Paths.get(temp.absolutePath), Paths.get(existing.absolutePath),
                    StandardCopyOption.REPLACE_EXISTING, StandardCopyOption.ATOMIC_MOVE)

            return true

        } finally {

            temp.delete()
        }
    }

    private fun digestFile(path: String) : ByteArray? {

        val md = MessageDigest.getInstance("MD5")
        try {
            Files.newInputStream(Paths.get(path)).use { str ->
                DigestInputStream(str, md).use { dstr ->
                    val buffer = ByteArray(1024)
                    while (dstr.read(buffer) != -1) {/*empty body*/}
                }
            }
        } catch (ex: java.nio.file.NoSuchFileException) {
            return null
        }

        return md.digest()
    }

    private fun makeGuardName(fileName: String): String {

        return fileName.replace(Regex("""[-.!@#$%^&*()+\\{}\[\];"?<>,~`]"""), "_").uppercase(Locale.getDefault())
    }
}