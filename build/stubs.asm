EXTERN proxy_fns:QWORD
.code

PUBLIC DllCanUnloadNow
DllCanUnloadNow PROC
    jmp QWORD PTR [proxy_fns + 0]
DllCanUnloadNow ENDP

PUBLIC DllGetActivationFactory
DllGetActivationFactory PROC
    jmp QWORD PTR [proxy_fns + 8]
DllGetActivationFactory ENDP

PUBLIC DllGetClassObject
DllGetClassObject PROC
    jmp QWORD PTR [proxy_fns + 16]
DllGetClassObject ENDP

END
