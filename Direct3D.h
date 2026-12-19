#pragma once

#include <d3d11.h>

namespace Direct3D
{
    // ウィンドウのクライアント領域に合わせて描画環境を初期化する。
    bool Initialize(HWND hWnd);

    // 描画環境が保持しているDirect3Dリソースを解放する。
    void Release();

    // 描画先を設定し、カラーと深度をクリアする。
    void BeginDraw();

    // 描画結果を画面へ表示する。
    void EndDraw();

    ID3D11Device* GetDevice();
    ID3D11DeviceContext* GetContext();
}
