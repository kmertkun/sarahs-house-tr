; version.dll export iletimi
EXTERN g_real:QWORD
.code
px_GetFileVersionInfoA PROC
  jmp QWORD PTR [g_real+0]
px_GetFileVersionInfoA ENDP
px_GetFileVersionInfoByHandle PROC
  jmp QWORD PTR [g_real+8]
px_GetFileVersionInfoByHandle ENDP
px_GetFileVersionInfoExA PROC
  jmp QWORD PTR [g_real+16]
px_GetFileVersionInfoExA ENDP
px_GetFileVersionInfoExW PROC
  jmp QWORD PTR [g_real+24]
px_GetFileVersionInfoExW ENDP
px_GetFileVersionInfoSizeA PROC
  jmp QWORD PTR [g_real+32]
px_GetFileVersionInfoSizeA ENDP
px_GetFileVersionInfoSizeExA PROC
  jmp QWORD PTR [g_real+40]
px_GetFileVersionInfoSizeExA ENDP
px_GetFileVersionInfoSizeExW PROC
  jmp QWORD PTR [g_real+48]
px_GetFileVersionInfoSizeExW ENDP
px_GetFileVersionInfoSizeW PROC
  jmp QWORD PTR [g_real+56]
px_GetFileVersionInfoSizeW ENDP
px_GetFileVersionInfoW PROC
  jmp QWORD PTR [g_real+64]
px_GetFileVersionInfoW ENDP
px_VerFindFileA PROC
  jmp QWORD PTR [g_real+72]
px_VerFindFileA ENDP
px_VerFindFileW PROC
  jmp QWORD PTR [g_real+80]
px_VerFindFileW ENDP
px_VerInstallFileA PROC
  jmp QWORD PTR [g_real+88]
px_VerInstallFileA ENDP
px_VerInstallFileW PROC
  jmp QWORD PTR [g_real+96]
px_VerInstallFileW ENDP
px_VerLanguageNameA PROC
  jmp QWORD PTR [g_real+104]
px_VerLanguageNameA ENDP
px_VerLanguageNameW PROC
  jmp QWORD PTR [g_real+112]
px_VerLanguageNameW ENDP
px_VerQueryValueA PROC
  jmp QWORD PTR [g_real+120]
px_VerQueryValueA ENDP
px_VerQueryValueW PROC
  jmp QWORD PTR [g_real+128]
px_VerQueryValueW ENDP
END
