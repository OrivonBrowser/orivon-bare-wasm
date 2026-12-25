# The tags of longjmp() and of C++ exceptions. The C library is built for programs that load libraries, where the loader brings them.
	.tagtype	__c_longjmp i32
	.globl	__c_longjmp
__c_longjmp:
	.tagtype	__cpp_exception i32
	.globl	__cpp_exception
__cpp_exception:
# The option a host starts the program with to hold it before it runs an app's bundle: lib/runtime.js of bare-sidecar, wait().
	.section	.custom_section.orivon.waits,"",@
	.ascii	"--wait"
