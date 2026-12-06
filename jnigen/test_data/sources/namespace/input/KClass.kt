import smjni.jnigen.ExposeToNative
import smjni.jnigen.CalledByNative

@ExposeToNative
open class KBase

@ExposeToNative
class KClass @CalledByNative constructor(i: Int) : KBase() {
    @CalledByNative
    fun foo() {
    }

    @CalledByNative
    fun bar(arr: Array<KClass>) {
    }

    @CalledByNative
    val field = 1

    external fun ext(c: Char) : Any
}
