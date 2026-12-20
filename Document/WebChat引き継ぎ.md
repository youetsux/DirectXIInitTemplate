# TKSamp01 開発履歴・現状・今後の計画

更新日：2026年12月21日

## 1. この文書の目的

この文書は、ローカルで進めているDirectX11／DirectXTKプロジェクト `TKSamp01` を、Web版ChatGPTなど別のチャットへ引き継ぐための資料である。

元の `AGENTS.md` には作業開始前の状態が多く残っているため、現在の実装状況についてはこの文書を優先して参照すること。ただし、コーディング規約や授業方針は引き続き `AGENTS.md` に従う。

## 2. 作業対象

```text
D:\DirectXTKProjects\TKSamp01
```

開発環境と主要設定は次のとおり。

- Windows
- Visual Studio 2026
- C++20
- プラットフォームツールセット v145
- 主な確認構成は x64 Debug
- DirectXTKはプロジェクト内にソースを同梱し、プロジェクト参照で静的リンク
- `d3d11.lib` と `d3dcompiler.lib` をリンク
- x64 Debug／Releaseではプリコンパイル済みヘッダー `pch.h` を使用

## 3. 開発上の重要な方針

- 説明、進捗、コメントは日本語で記述する。
- ラムダ式、三項演算子、`ComPtr` は使用しない。
- COMリソースは生ポインタと明示的な `Release()` で管理する。
- 新規C++ファイルはUTF-8 BOMを基本とする。
- HLSLは実行時コンパイルの都合によりUTF-8 BOMなしとする。
- 新規cppでは `pch.h` を最初にインクルードする。
- 単一のシステムはnamespace、複数インスタンスが必要な描画データはクラスを使用する。
- `myWindows.h / myWindows.cpp` は、明示的な依頼がない限り変更しない。
- 未指示の設定変更、大規模な名前変更、機能削除は行わない。
- 教材用途のため、処理の流れを追える単純さを優先する。
- 描画基盤の共通化は一旦終了し、今後は水面表現を優先する。
- 波形は現在CPU計算。GPUへ移す場合は、まず頂点シェーダーで同じ式を再現する方針。
- FFT、流体シミュレーション、外部モデル読み込みなどはまだ追加しない。

## 4. ここまでの構築履歴

### 4.1 Win32ウィンドウ

既存の `myWindows` namespaceを使用している。

公開APIは次のとおり。

```cpp
namespace myWindows
{
    bool Initialize(int width, int height);
    bool ProcessMessage();
    HWND GetHandle();
}
```

ウィンドウ生成、クライアント領域調整、メッセージ処理は既存コードを維持している。

過去に日本語コメントの文字化けを修正し、現在はUTF-8 BOMで正常に表示されている。

### 4.2 Direct3D描画基盤

`Direct3D.h / Direct3D.cpp` を作成した。

`Direct3D` namespaceが次のリソースを管理する。

- `ID3D11Device`
- `ID3D11DeviceContext`
- `IDXGISwapChain`
- `ID3D11RenderTargetView`
- 深度バッファ
- `ID3D11DepthStencilView`
- `D3D11_VIEWPORT`

主なAPIは次のとおり。

```cpp
namespace Direct3D
{
    bool Initialize(HWND hWnd);
    void Release();

    void BeginDraw();
    void EndDraw();

    ID3D11Device* GetDevice();
    ID3D11DeviceContext* GetContext();
}
```

`BeginDraw()` で描画先設定、カラークリア、深度クリアを行い、`EndDraw()` で `Present()` を行う。

描画領域は初期化時のWindowsクライアント領域に合わせている。現時点では、実行中のウィンドウサイズ変更、DPI変更、デバイスロストへの再生成処理は未実装。

### 4.3 水面格子メッシュ

`WaterSurface.h / WaterSurface.cpp` に規則格子を実装した。

現在の設定は次のとおり。

```cpp
WaterGridSettings waterGridSettings =
{
    32,
    32,
    0.25f
};
```

つまり、32×32頂点、1,024頂点の格子である。インデックスは固定で、三角形リストとして描画する。

頂点形式は次のとおり。

```cpp
struct WaterVertex
{
    DirectX::SimpleMath::Vector3 position;
    DirectX::SimpleMath::Vector3 normal;
    DirectX::SimpleMath::Vector2 textureCoordinate;
};
```

### 4.4 水面描画

`WaterRenderer.h / WaterRenderer.cpp` と、次のHLSLを作成した。

- `WaterVS.hlsl`
- `WaterPS.hlsl`

現在の描画内容は次のとおり。

- 透視投影
- 固定カメラ
- 32×32水面格子
- CPU更新された頂点位置と法線
- 64×64の手続き生成した青い市松テクスチャ
- テクスチャ座標の繰り返し
- 頂点法線を使用した単純な拡散光

HLSLは実行時に `D3DCompileFromFile()` でコンパイルする。シェーダーファイルは実行ファイルのあるディレクトリから探す。

Visual Studioプロジェクトでは、HLSLを出力ディレクトリへコピーする設定を追加済み。

### 4.5 MeshBuffer

`MeshBuffer.h / MeshBuffer.cpp` を作成した。

次の定型処理を担当する。

- 頂点バッファ生成
- インデックスバッファ生成
- 動的頂点バッファの `Map / Unmap`
- 頂点・インデックスバッファのセット
- プリミティブトポロジーのセット
- `DrawIndexed()`
- リソース解放

水面では動的頂点バッファを使用し、インデックスバッファは不変としている。

### 4.6 ConstantBuffer

`ConstantBuffer.h` に型付きの定数バッファを実装した。

```cpp
template<class T>
class ConstantBuffer;
```

更新方式は2種類から選択できる。

```cpp
enum class BufferUpdateMode
{
    Default,
    Dynamic
};
```

#### Default方式

- `D3D11_USAGE_DEFAULT`
- `UpdateSubresource()`

#### Dynamic方式

- `D3D11_USAGE_DYNAMIC`
- `D3D11_CPU_ACCESS_WRITE`
- `D3D11_MAP_WRITE_DISCARD`
- `Map / memcpy / Unmap`

使用例：

```cpp
ConstantBuffer<SceneData> sceneBuffer;
ConstantBuffer<WorldData> worldBuffer;

sceneBuffer.Initialize(device);
worldBuffer.Initialize(device, BufferUpdateMode::Dynamic);

sceneBuffer.Update(context, sceneData);
worldBuffer.Update(context, worldData);

sceneBuffer.SetVertexShader(context, 0);
worldBuffer.SetVertexShader(context, 1);

worldBuffer.Release();
sceneBuffer.Release();
```

定数バッファへ渡す構造体のサイズは16バイト単位である必要がある。`static_assert` で検査している。

### 4.7 ShaderPipeline

`ShaderPipeline.h / ShaderPipeline.cpp` を作成した。

次の処理をまとめている。

- HLSLファイルパス生成
- 頂点シェーダーのコンパイルと生成
- ピクセルシェーダーのコンパイルと生成
- InputLayout生成
- RasterizerState生成
- 描画時の一括セット
- リソース解放

現在の `ShaderPipelineSettings` は比較的詳細な設定を要求する。これをMaterial層などで隠す案も出たが、基盤整理が長くなったため一旦保留している。

今後、必要性が明確になるまでは追加の抽象化を行わない。

### 4.8 TextureResource

`TextureResource.h / TextureResource.cpp` を作成した。

現在はCPUメモリ上の画像データから、次を生成・管理する。

- 不変の `Texture2D`
- `ShaderResourceView`
- `SamplerState`
- ピクセルシェーダーへのセット
- 描画後のSRV解除
- リソース解放

現時点では、1ミップ・2D・不変テクスチャの最小実装である。外部画像ファイル読み込みはまだ実装していない。

将来、画像ファイルを使う場合はDirectXTKの `WICTextureLoader` または `DDSTextureLoader` を利用する方針。

### 4.9 RenderObject

`RenderObject.h / RenderObject.cpp` を作成した。

`RenderObject` は次を組み合わせる。

- `MeshBuffer`
- `ShaderPipeline`
- 複数の `TextureResource`

重要：`RenderObject` はこれらのGPUリソースを所有しない。参照だけを保持する。

複数テクスチャは `TextureBinding` で指定する。

```cpp
struct TextureBinding
{
    TextureResource* texture;
    unsigned int textureSlot;
    unsigned int samplerSlot;
};
```

`RenderObject::Draw()` 内で次を行う。

- ShaderPipelineのセット
- 登録された複数テクスチャのセット
- MeshBufferの描画
- 使用したSRVの解除
- RasterizerStateの解除

定数バッファはデータの種類と更新タイミングが描画対象ごとに異なるため、意図的に `RenderObject` の外へ残している。

### 4.10 CPUによる複数波の合成

`WaterSurface` に `WaveParameter` を追加した。

```cpp
struct WaveParameter
{
    DirectX::SimpleMath::Vector2 direction;
    float amplitude;
    float wavelength;
    float speed;
};
```

現在は4本の正弦波をCPUで合成している。

| 波 | 方向 | 振幅 | 波長 | 速度 |
|---|---|---:|---:|---:|
| 1 | (1.0, 0.2) | 0.16 | 4.5 | 0.70 |
| 2 | (-0.5, 1.0) | 0.10 | 2.8 | 0.50 |
| 3 | (1.0, -1.0) | 0.055 | 1.6 | 0.35 |
| 4 | (-1.0, -0.5) | 0.025 | 0.9 | 0.25 |

方向ベクトルは設定後に正規化する。波長が0以下の波は更新処理で無視する。

高さ計算の概念は次のとおり。

```cpp
waveNumber = 2π / wavelength;
distance = position.x * direction.x
         + position.z * direction.y;
phase = waveNumber * (distance + time * speed);
height += sin(phase) * amplitude;
```

すべての波を合成した後、左右・前後の高さ差から各頂点の法線を再計算している。

波設定は次のAPIで差し替え・取得できる。

```cpp
void SetWaveParameters(
    const std::vector<WaveParameter>& newWaveParameters);

const std::vector<WaveParameter>& GetWaveParameters() const;
```

## 5. 現在の主なファイル構成

```text
TKSamp01/
├─ ConstantBuffer.h
├─ Direct3D.h
├─ Direct3D.cpp
├─ MeshBuffer.h
├─ MeshBuffer.cpp
├─ RenderObject.h
├─ RenderObject.cpp
├─ ShaderPipeline.h
├─ ShaderPipeline.cpp
├─ TextureResource.h
├─ TextureResource.cpp
├─ WaterSurface.h
├─ WaterSurface.cpp
├─ WaterRenderer.h
├─ WaterRenderer.cpp
├─ WaterVS.hlsl
├─ WaterPS.hlsl
├─ myWindows.h
├─ myWindows.cpp
├─ pch.h
├─ pch.cpp
├─ winMain.cpp
├─ TKSamp01.vcxproj
├─ TKSamp01.vcxproj.filters
└─ TKSamp01.slnx
```

## 6. 現在の処理の流れ

`winMain.cpp` の概念的な流れは次のとおり。

```cpp
myWindows::Initialize(1024, 768);
Direct3D::Initialize(myWindows::GetHandle());

WaterSurface waterSurface(waterGridSettings);
WaterRenderer::Initialize(waterSurface);

while (myWindows::ProcessMessage())
{
    waterSurface.Update(elapsedTime);

    Direct3D::BeginDraw();
    WaterRenderer::Draw(waterSurface);
    Direct3D::EndDraw();
}

WaterRenderer::Release();
Direct3D::Release();
```

`WaterRenderer::Draw()` の概念的な流れは次のとおり。

```cpp
waterRenderObject.UpdateVertices(
    context,
    waterSurface.GetVertices(),
    waterSurface.GetVertexCount()
);

sceneConstantBuffer.Update(context, sceneConstants);
waterConstantBuffer.Update(context, waterConstants);

sceneConstantBuffer.SetVertexShader(context, 0);
waterConstantBuffer.SetVertexShader(context, 1);
waterConstantBuffer.SetPixelShader(context, 1);

waterRenderObject.Draw(context);
```

## 7. リソース所有と解放順序

現在の主な所有関係は次のとおり。

- `WaterRenderer` namespace
  - `MeshBuffer waterMesh`
  - `ShaderPipeline waterPipeline`
  - `TextureResource waterTexture`
  - `RenderObject waterRenderObject`
  - `ConstantBuffer<SceneConstants>`
  - `ConstantBuffer<WaterConstants>`
- `RenderObject`
  - 上記リソースへの非所有参照

解放時は、最初に `RenderObject::Reset()` で参照を外し、その後に各GPUリソースを解放する。

```cpp
waterRenderObject.Reset();
waterTexture.Release();
waterPipeline.Release();
waterConstantBuffer.Release();
sceneConstantBuffer.Release();
waterMesh.Release();
```

## 8. 最終確認結果

最終確認時点で次を確認済み。

- x64 Debugビルド成功
- 警告0
- エラー0
- 水面の市松テクスチャ表示
- 複数方向の大きなうねりと細かな波の合成
- 時間経過による波形移動
- 合成後の高さに追従した法線と明暗
- アプリケーションの正常終了
- 終了後にテストウィンドウが残らないこと

## 9. 現在わかっている制約

- 波形更新と法線計算は毎フレームCPUで行う。
- 毎フレーム、動的頂点バッファへ全頂点を転送する。
- 現在の格子は32×32頂点なので、検証用途としては問題ない。
- 水面の質感は青い市松模様と拡散光のみで、海面らしい反射表現はまだない。
- スペキュラー反射、フレネル、環境反射、ノーマルマップ、泡は未実装。
- カメラは固定。
- ウィンドウの実行中リサイズには未対応。
- `ShaderPipelineSettings` の記述量は多いが、追加抽象化は一旦保留。
- `TextureResource` は外部画像ファイル読み込みに未対応。
- ソースツリー自体はローカルではGitリポジトリとして認識できなかった。ユーザー側には元データを保持したGitがあるとのこと。

## 10. 次に行う作業

描画基盤の整理は一旦終了し、水面表現へ戻る。

次の第一候補は、スペキュラー反射の追加である。

### 推奨する次の小さなステップ

1. `SceneConstants` にカメラ位置とライト方向を追加する。
2. 16バイト境界を崩さないように定数バッファ構造体を調整する。
3. `WaterPS.hlsl` で法線、ライト方向、視線方向を使用する。
4. まずBlinn-Phongまたは単純な鏡面反射を追加する。
5. ビルドと実行画面でハイライトの移動を確認する。

この段階では、フレネルや環境反射まで一度に追加しない。

### その次の候補

1. フレネル係数を追加する。
2. 水面色と反射色を視線角度で補間する。
3. 必要に応じてノーマルマップを追加する。
4. 外部テクスチャ読み込みをDirectXTKで実装する。
5. 波形のCPU計算結果と頂点シェーダー計算結果を比較する。

## 11. 中期的な計画

### フェーズA：水面の見た目

- 現在の複合波パラメータを調整
- スペキュラー反射
- フレネル効果
- 水面のベース色と透明感の調整
- 必要ならノーマルマップ

### フェーズB：周辺環境

- 簡単な空色または環境色
- 環境反射の検討
- カメラ操作
- デバッグ表示

### フェーズC：GPU波形

- `WaveParameter` をGPUへ渡せる構造へ整理
- 定数バッファで波配列と時間を渡す
- 頂点シェーダーで高さを計算
- 頂点シェーダーで法線を求める方法を検討
- CPU版との見た目と負荷を比較

### フェーズD：高度な方式の比較

- Gerstner Wave
- 波動方程式
- FFT

フェーズDは教材として必要性が明確になってから検討する。現時点では実装しない。

## 12. Webチャットへ渡す際の指示文

次の文章と、このMarkdownおよび関連ソースをWebチャットへ渡す。

```text
添付した「WebChat引き継ぎ.md」を最初から最後まで読み、現在の実装状況と開発方針を把握してください。

作業対象は D:\DirectXTKProjects\TKSamp01 です。

既存のAGENTS.mdに書かれたコーディング規約を維持しつつ、実装済みの状態についてはWebChat引き継ぎ.mdを優先してください。

描画基盤の追加リファクタリングは一旦行わず、次は水面表現を進めます。まず現状を確認し、スペキュラー反射の追加について相談してください。私が実装を依頼するまでは、勝手にファイルを変更しないでください。

説明とソースコードのコメントは日本語にしてください。ラムダ式、三項演算子、ComPtrは使用しないでください。
```

## 13. 再開時の注意

- まず実ファイルを読み、本文と差異がないか確認する。
- 実装依頼か相談かを区別し、相談だけの場合はファイルを変更しない。
- 既存の動作を壊さない小さな変更単位で進める。
- ビルド可能な環境ではx64 Debugを確認する。
- 実行確認できない場合は、その旨を明示する。
- これ以上の共通描画基盤の追加は、実際に重複が発生してから検討する。
- 次回は水面の話から再開する。
