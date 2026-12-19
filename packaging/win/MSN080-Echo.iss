; MSN080 Echo — Windows インストーラー（Inno Setup 6）
; GitHub Actions から:  iscc /DMyAppVersion=<ver> packaging\win\MSN080-Echo.iss
; AppId は製品ごとに固定。更新で変えない
#define MyAppName "MSN080 Echo"
#define BaseName "MSN080-Echo"
#define Target "MSN080Echo"
#define AppGuid "{{B9360A12-6F13-4E7F-AE39-AB03B95C2FC1}"
#define SupportURL "https://github.com/kazufumi01/MSN080Echo/issues"
#include "common.iss"
