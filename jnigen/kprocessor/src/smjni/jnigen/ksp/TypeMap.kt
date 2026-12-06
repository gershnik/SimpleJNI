/*
 Copyright 2021 SimpleJNI Contributors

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
import com.google.devtools.ksp.processing.KSPLogger
import com.google.devtools.ksp.processing.Resolver
import com.google.devtools.ksp.symbol.ClassKind
import com.google.devtools.ksp.symbol.KSClassDeclaration
import com.google.devtools.ksp.symbol.KSType
import com.google.devtools.ksp.symbol.KSTypeParameter
import com.google.devtools.ksp.symbol.KSTypeReference
import com.google.devtools.ksp.symbol.Modifier

@KspExperimental
internal class TypeMap(private val resolver: Resolver, private val logger: KSPLogger) {

    private val _javaToCppNameMap = mutableMapOf(
        Pair("java.lang.Object",    "jobject"),
        Pair("java.lang.String",    "jstring"),
        Pair("java.lang.Throwable", "jthrowable"),
        Pair("java.lang.Class",     "jclass"),
        Pair("java.nio.ByteBuffer", "jByteBuffer"),

        Pair("kotlin.BooleanArray", "jbooleanArray"),
        Pair("kotlin.ByteArray",    "jbyteArray"),
        Pair("kotlin.CharArray",    "jcharArray"),
        Pair("kotlin.ShortArray",   "jshortArray"),
        Pair("kotlin.IntArray",     "jintArray"),
        Pair("kotlin.LongArray",    "jlongArray"),
        Pair("kotlin.FloatArray",   "jfloatArray"),
        Pair("kotlin.DoubleArray",  "jdoubleArray")
    )

    private val _boxedPrimitivesMap = mapOf(
        Pair("kotlin.Boolean", "java.lang.Boolean"),
        Pair("kotlin.Byte",    "java.lang.Byte"),
        Pair("kotlin.Char",    "java.lang.Character"),
        Pair("kotlin.Short",   "java.lang.Short"),
        Pair("kotlin.Int",     "java.lang.Integer"),
        Pair("kotlin.Long",    "java.lang.Long"),
        Pair("kotlin.Float",   "java.lang.Float"),
        Pair("kotlin.Double",  "java.lang.Double")
    )

    private val _exposedClasses = mutableMapOf<JavaClassInfo, ClassContent>()
    val exposedClasses: Map<JavaClassInfo, ClassContent>
        get() = _exposedClasses

    private val _exposedArrays = mutableSetOf<String>()
    val exposedArrays: Set<String>
        get() = _exposedArrays

    private val _byFile = mutableMapOf<String, MutableList<JavaClassInfo>>()
    val classHeaders: Collection<String>
        get() = _byFile.keys

    fun addJavaToCppMapping(qualifiedName: String, cppName: String) {
        _javaToCppNameMap[qualifiedName] = cppName
    }

    fun addExposedClass(classInfo: JavaClassInfo, content: ClassContent, header: String) {
        _exposedClasses[classInfo] = content
        _byFile.computeIfAbsent(header) { mutableListOf() }.add(classInfo)
    }

    fun isMappedJavaType(qualifiedName: String) = _javaToCppNameMap.containsKey(qualifiedName)

    fun classesInHeader(header: String) : Sequence<ClassContent> {
        return (_byFile[header] ?: emptyList()).asSequence().map { _exposedClasses[it]!! }
    }

    fun nativeNameOf(javaName: String): String {

        return _javaToCppNameMap[javaName] ?: throw Exception("Name $javaName is not mapped")
    }

    fun nativeNameOf(type: KSType): String {

        return when (val starProjection = type.starProjection()) {
            resolver.builtIns.booleanType    -> "jboolean"
            resolver.builtIns.byteType       -> "jbyte"
            resolver.builtIns.charType       -> "jchar"
            resolver.builtIns.shortType      -> "jshort"
            resolver.builtIns.intType        -> "jint"
            resolver.builtIns.longType       -> "jlong"
            resolver.builtIns.floatType      -> "jfloat"
            resolver.builtIns.doubleType     -> "jdouble"
            resolver.builtIns.unitType       -> "void"
            resolver.builtIns.anyType        -> "jobject"
            resolver.builtIns.arrayType -> {

                val itemTypeReference = type.arguments.first().type!!
                val primitive = isPrimitive(itemTypeReference)
                val itemTypeName = if (primitive) {
                    val decl = itemTypeReference.resolve().declaration
                    val javaName = _boxedPrimitivesMap[decl.qualifiedName!!.asString()]!!
                    _javaToCppNameMap.computeIfAbsent(javaName) {
                        val typeName = (decl.qualifiedName ?: decl.simpleName).asString()
                        throw ProcessingException("$typeName (Java name: $javaName) is not exposed to C++ via annotation or command line", decl)
                    }
                } else {
                    nativeNameOf(itemTypeReference.resolve())
                }
                val arrayTypeName = "${itemTypeName}Array"
                if (itemTypeName != "jobject") {
                    _exposedArrays.add(itemTypeName)
                }
                arrayTypeName
            }
            else -> {
                val decl = starProjection.declaration
                if (decl is KSTypeParameter) {
                    for (bound in decl.bounds) {
                        val cur = bound.resolve()
                        val curDecl = cur.declaration
                        if (curDecl is KSClassDeclaration && curDecl.classKind == ClassKind.CLASS)
                            return nativeNameOf(cur)
                    }
                    val first = decl.bounds.first().resolve()
                    return nativeNameOf(first)
                }
                if (decl is KSClassDeclaration && (Modifier.VALUE in decl.modifiers || Modifier.INLINE in decl.modifiers)) {
                    throw ProcessingException("Value class ${(decl.qualifiedName ?: decl.simpleName).asString()} cannot be used from C++", decl)
                }
                val javaName = resolver.getJavaNameOfKotlinType(starProjection.declaration)
                _javaToCppNameMap.computeIfAbsent(javaName) {
                    val typeName = (type.declaration.qualifiedName ?: type.declaration.simpleName).asString()
                    throw ProcessingException("$typeName (Java name: $javaName) is not exposed to C++ via annotation or command line", decl)
                }
            }
        }
    }

    fun wrapperNameOf(type: KSType, isArgument: Boolean) : String {
        return wrapperNameOf(nativeNameOf(type), isArgument)
    }

    fun wrapperNameOf(cppType: String, isArgument: Boolean) : String {
        return when (cppType) {

            "jboolean"    -> "jboolean"
            "jbyte"       -> "jbyte"
            "jchar"       -> "jchar"
            "jshort"      -> "jshort"
            "jint"        -> "jint"
            "jlong"       -> "jlong"
            "jfloat"      -> "jfloat"
            "jdouble"     -> "jdouble"
            "void"        -> "void"
            else -> {
                if (isArgument)
                    "const smjni::auto_java_ref<$cppType> &"
                else
                    "smjni::local_java_ref<$cppType>"
            }
        }
    }

    private fun isPrimitive(typeReference: KSTypeReference) : Boolean {
        return when (typeReference.resolve()) {
            resolver.builtIns.booleanType -> true
            resolver.builtIns.byteType -> true
            resolver.builtIns.charType -> true
            resolver.builtIns.shortType -> true
            resolver.builtIns.intType -> true
            resolver.builtIns.longType -> true
            resolver.builtIns.floatType -> true
            resolver.builtIns.doubleType -> true
            else -> false
        }
    }
}