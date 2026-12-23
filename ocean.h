#pragma once
#include "build/vertex.h"
#include "build/grid.h"
#include "build/longField.h"
#include "build/largeField.h"
#include "build/fineField.h"
#include "build/air.h"
#include "build/shadowMap.h"
#include "build/atmosphere.h"
#include "build/sky.h"
#include "build/water.h"
#include "build/spray.h"
#include "build/marine.h"
#include "build/jelly.h"
#include "build/gel.h"
#include "build/radiance.h"
#include "build/sparkle.h"
#include "build/composite.h"

struct Surface {
    ComPtr<ID3D11RenderTargetView> target;
    ComPtr<ID3D11ShaderResourceView> view;
    D3D11_VIEWPORT viewport{};
    ComPtr<ID3D11Texture2D> multisampled,resolved;
    void init(ID3D11Device* dev,ID3D11DeviceContext* ctx,UINT width,UINT height,bool smooth=false){
        D3D11_TEXTURE2D_DESC d{};
        d.Width=width;d.Height=height;d.ArraySize=1;d.SampleDesc.Count=1;
        d.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
        d.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        d.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
        ComPtr<ID3D11Texture2D> texture;
        check(dev->CreateTexture2D(&d,nullptr,&texture));
        // Keep the mip chain single-sampled, resolving the fine jellyfish
        // silhouettes and filaments before they are refracted by the water.
        UINT levels=0;
        if(smooth&&SUCCEEDED(dev->CheckMultisampleQualityLevels(d.Format,4,&levels))&&levels){
            resolved=texture;
            d.SampleDesc.Count=4;d.MipLevels=1;d.MiscFlags=0;
            d.BindFlags=D3D11_BIND_RENDER_TARGET;
            check(dev->CreateTexture2D(&d,nullptr,&multisampled));
        }
        check(dev->CreateRenderTargetView(multisampled?multisampled.Get():texture.Get(),nullptr,&target));
        check(dev->CreateShaderResourceView(texture.Get(),nullptr,&view));
        const float clear[4]{};
        ctx->ClearRenderTargetView(target.Get(),clear);
        finish(ctx);
        viewport={0,0,float(width),float(height),0,1};
    }
    void finish(ID3D11DeviceContext* ctx){
        if(multisampled)ctx->ResolveSubresource(resolved.Get(),0,multisampled.Get(),0,DXGI_FORMAT_R16G16B16A16_FLOAT);
        ctx->GenerateMips(view.Get());
    }
};
class Ocean {
    PanelTexture panel;
    ID3D11DeviceContext* ctx;
    ComPtr<ID3D11VertexShader> screen,grid,spray,marine,jelly;
    ComPtr<ID3D11PixelShader> longField,largeField,fineField,air,shadowMap,atmosphere,sky,water,sparkle,composite,radiance,gel;
    ComPtr<ID3D11Buffer> cb,indices;
    ComPtr<ID3D11SamplerState> linear,polar,edge;
    ComPtr<ID3D11BlendState> add;
    ComPtr<ID3D11DepthStencilState> readDepth;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11ShaderResourceView> noise;
    ComPtr<ID3D11DepthStencilView> depth;
    Surface deep[2],swell[2],ripples,dome,hdr,scattering,shadows,shoals,medusae;
    int current=0;
    void pass(Surface& out,ID3D11PixelShader* shader){
        ctx->RSSetViewports(1,&out.viewport);
        ctx->OMSetRenderTargets(1,out.target.GetAddressOf(),nullptr);
        ctx->PSSetShader(shader,nullptr,0);
        ctx->Draw(3,0);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        ctx->GenerateMips(out.view.Get());
    }
public:
    Ocean(ID3D11Device* dev,ID3D11DeviceContext* context):ctx(context){
        check(dev->CreateVertexShader(g_vertex,sizeof g_vertex,nullptr,&screen));
        check(dev->CreateVertexShader(g_grid,sizeof g_grid,nullptr,&grid));
        check(dev->CreatePixelShader(g_longField,sizeof g_longField,nullptr,&longField));
        check(dev->CreatePixelShader(g_largeField,sizeof g_largeField,nullptr,&largeField));
        check(dev->CreatePixelShader(g_fineField,sizeof g_fineField,nullptr,&fineField));
        check(dev->CreatePixelShader(g_air,sizeof g_air,nullptr,&air));
        check(dev->CreatePixelShader(g_shadowMap,sizeof g_shadowMap,nullptr,&shadowMap));
        check(dev->CreatePixelShader(g_atmosphere,sizeof g_atmosphere,nullptr,&atmosphere));
        check(dev->CreatePixelShader(g_sky,sizeof g_sky,nullptr,&sky));
        check(dev->CreatePixelShader(g_water,sizeof g_water,nullptr,&water));
        check(dev->CreateVertexShader(g_jelly,sizeof g_jelly,nullptr,&jelly));
        check(dev->CreatePixelShader(g_gel,sizeof g_gel,nullptr,&gel));
        check(dev->CreateVertexShader(g_marine,sizeof g_marine,nullptr,&marine));
        check(dev->CreatePixelShader(g_radiance,sizeof g_radiance,nullptr,&radiance));
        check(dev->CreateVertexShader(g_spray,sizeof g_spray,nullptr,&spray));
        check(dev->CreatePixelShader(g_sparkle,sizeof g_sparkle,nullptr,&sparkle));
        check(dev->CreatePixelShader(g_composite,sizeof g_composite,nullptr,&composite));
        D3D11_BLEND_DESC blend{};
        blend.RenderTarget[0]={TRUE,D3D11_BLEND_ONE,D3D11_BLEND_ONE,D3D11_BLEND_OP_ADD,D3D11_BLEND_ONE,D3D11_BLEND_ONE,D3D11_BLEND_OP_ADD,D3D11_COLOR_WRITE_ENABLE_ALL};
        check(dev->CreateBlendState(&blend,&add));
        D3D11_DEPTH_STENCIL_DESC depthState{};
        depthState.DepthEnable=TRUE;depthState.DepthFunc=D3D11_COMPARISON_LESS;
        check(dev->CreateDepthStencilState(&depthState,&readDepth));
        D3D11_BUFFER_DESC bd{sizeof scene,D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER};
        check(dev->CreateBuffer(&bd,nullptr,&cb));
        ctx->VSSetConstantBuffers(0,1,cb.GetAddressOf());
        ctx->PSSetConstantBuffers(0,1,cb.GetAddressOf());
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        std::vector<UINT> triangles;
        triangles.reserve(rings*sectors*6);
        for(int i=0;i<rings;i++)for(int j=0;j<sectors;j++){
            UINT a=i*sectors+j,b=i*sectors+(j+1)%sectors;
            triangles.insert(triangles.end(),{a,b,a+sectors,b,b+sectors,a+sectors});
        }
        bd.ByteWidth=UINT(triangles.size()*4);bd.BindFlags=D3D11_BIND_INDEX_BUFFER;
        D3D11_SUBRESOURCE_DATA data{triangles.data()};
        check(dev->CreateBuffer(&bd,&data,&indices));
        ctx->IASetIndexBuffer(indices.Get(),DXGI_FORMAT_R32_UINT,0);
        D3D11_RASTERIZER_DESC rd{};
        rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;rd.DepthClipEnable=TRUE;rd.MultisampleEnable=TRUE;
        check(dev->CreateRasterizerState(&rd,&raster));
        ctx->RSSetState(raster.Get());
        D3D11_SAMPLER_DESC sd{};
        sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;
        sd.MaxLOD=D3D11_FLOAT32_MAX;
        check(dev->CreateSamplerState(&sd,&linear));
        sd.AddressV=D3D11_TEXTURE_ADDRESS_CLAMP;
        check(dev->CreateSamplerState(&sd,&polar));
        sd.AddressU=D3D11_TEXTURE_ADDRESS_CLAMP;
        check(dev->CreateSamplerState(&sd,&edge));
        ctx->PSSetSamplers(2,1,edge.GetAddressOf());
        ctx->PSSetSamplers(0,1,linear.GetAddressOf());
        ctx->PSSetSamplers(1,1,polar.GetAddressOf());
        ctx->VSSetSamplers(0,1,linear.GetAddressOf());
        ctx->VSSetSamplers(2,1,edge.GetAddressOf());
        std::mt19937 rng(1234);
        // Tileable value noise and inverted cellular distance for cloud erosion.
        std::vector<BYTE> values(64*64*64*2);
        for(int i=0;i<64*64*64;i++)values[2*i]=BYTE(rng()>>24);
        auto randomPoint=[&](){return (rng()>>8)*(1.f/16777216.f);};
        V4 cells[512];
        for(auto& p:cells)p={randomPoint(),randomPoint(),randomPoint(),0};
        for(int z=0;z<64;z++)for(int y=0;y<64;y++)for(int x=0;x<64;x++){
            float closest=1;
            for(int k=z/8-1;k<=z/8+1;k++)for(int j=y/8-1;j<=y/8+1;j++)for(int i=x/8-1;i<=x/8+1;i++){
                const auto& f=cells[(i&7)+8*(j&7)+64*(k&7)];
                float dx=(x+.5f)/8-i-f.x,dy=(y+.5f)/8-j-f.y,dz=(z+.5f)/8-k-f.z;
                closest=std::min(closest,dx*dx+dy*dy+dz*dz);
            }
            values[2*(x+64*y+4096*z)+1]=BYTE((1-sqrtf(closest))*255);
        }
        D3D11_TEXTURE3D_DESC nd{64,64,64,1,DXGI_FORMAT_R8G8_UNORM,D3D11_USAGE_IMMUTABLE,D3D11_BIND_SHADER_RESOURCE};
        data={values.data(),128,128*64};
        ComPtr<ID3D11Texture3D> volume;
        check(dev->CreateTexture3D(&nd,&data,&volume));
        check(dev->CreateShaderResourceView(volume.Get(),nullptr,&noise));
        for(auto& f:deep)f.init(dev,ctx,FIELD_SIZE,FIELD_SIZE);
        for(auto& f:swell)f.init(dev,ctx,FIELD_SIZE,FIELD_SIZE);
        ripples.init(dev,ctx,FIELD_SIZE,FIELD_SIZE);
        scattering.init(dev,ctx,256,128);
        shadows.init(dev,ctx,512,512);
        dome.init(dev,ctx,2048,512);
        medusae.init(dev,ctx,2048,2048,true);
        shoals.init(dev,ctx,3072,1536);
    }
    void resize(ID3D11Device* dev,UINT width,UINT height){
        D3D11_TEXTURE2D_DESC d{};
        hdr=Surface{};
        hdr.init(dev,ctx,width,height);
        d.Width=width;d.Height=height;d.ArraySize=1;d.MipLevels=1;d.SampleDesc.Count=1;
        d.Format=DXGI_FORMAT_D32_FLOAT;d.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        ComPtr<ID3D11Texture2D> texture;
        check(dev->CreateTexture2D(&d,nullptr,&texture));
        check(dev->CreateDepthStencilView(texture.Get(),nullptr,depth.ReleaseAndGetAddressOf()));
    }
    void draw(ID3D11RenderTargetView* target){
        panel.update(ctx);
        ctx->UpdateSubresource(cb.Get(),0,nullptr,&scene,0,0);
        scene.previousEye={scene.x,scene.z,0,0};
        ID3D11ShaderResourceView* none[3]{};
        ctx->VSSetShaderResources(7,1,none);
        ctx->PSSetShaderResources(7,1,none);
        ctx->VSSetShaderResources(0,2,none);
        ctx->PSSetShaderResources(0,3,none);
        ctx->PSSetShaderResources(3,1,noise.GetAddressOf());
        ctx->VSSetShader(screen.Get(),nullptr,0);
        ctx->PSSetShaderResources(0,1,deep[current].view.GetAddressOf());
        pass(deep[current^1],longField.Get());
        ctx->PSSetShaderResources(7,1,deep[current^1].view.GetAddressOf());
        ctx->VSSetShaderResources(7,1,deep[current^1].view.GetAddressOf());
        ctx->PSSetShaderResources(0,1,swell[current].view.GetAddressOf());
        current^=1;
        pass(swell[current],largeField.Get());
        pass(ripples,fineField.Get());
        ctx->PSSetShaderResources(5,2,none);
        pass(scattering,air.Get());
        pass(shadows,shadowMap.Get());
        ctx->PSSetShaderResources(5,1,scattering.view.GetAddressOf());
        ctx->PSSetShaderResources(6,1,shadows.view.GetAddressOf());
        pass(dome,atmosphere.Get());
        ctx->PSSetShaderResources(9,2,none);
        if(scene.quality.x>0){
            constexpr float black[4]{};
            ctx->ClearRenderTargetView(shoals.target.Get(),black);
            ctx->RSSetViewports(1,&shoals.viewport);
            ctx->OMSetRenderTargets(1,shoals.target.GetAddressOf(),nullptr);
            ctx->OMSetBlendState(add.Get(),nullptr,~0u);
            ctx->VSSetShader(marine.Get(),nullptr,0);
            ctx->PSSetShader(radiance.Get(),nullptr,0);
            ctx->Draw(25*58*6,0);
            ctx->ClearRenderTargetView(medusae.target.Get(),black);
            ctx->RSSetViewports(1,&medusae.viewport);
            ctx->OMSetRenderTargets(1,medusae.target.GetAddressOf(),nullptr);
            ctx->VSSetShaderResources(0,1,swell[current].view.GetAddressOf());
            ctx->VSSetShader(jelly.Get(),nullptr,0);
            ctx->PSSetShader(gel.Get(),nullptr,0);
            ctx->DrawInstanced(JELLY_QUADS*6,JELLY_COUNT,0,0);
            ctx->OMSetBlendState(nullptr,nullptr,~0u);
            ctx->OMSetRenderTargets(0,nullptr,nullptr);
            medusae.finish(ctx);
            ctx->PSSetShaderResources(10,1,medusae.view.GetAddressOf());
            ctx->GenerateMips(shoals.view.Get());
            ctx->PSSetShaderResources(9,1,shoals.view.GetAddressOf());
            ctx->VSSetShader(screen.Get(),nullptr,0);
        }
        ID3D11ShaderResourceView* fields[]={swell[current].view.Get(),ripples.view.Get(),dome.view.Get()};
        ctx->VSSetShaderResources(0,2,fields);
        ctx->PSSetShaderResources(0,3,fields);
        D3D11_VIEWPORT vp{0,0,scene.width,scene.height,0,1};
        ctx->RSSetViewports(1,&vp);
        ctx->OMSetRenderTargets(1,hdr.target.GetAddressOf(),nullptr);
        ctx->PSSetShader(sky.Get(),nullptr,0);
        ctx->Draw(3,0);
        ctx->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH,1,0);
        ctx->OMSetRenderTargets(1,hdr.target.GetAddressOf(),depth.Get());
        ctx->VSSetShader(grid.Get(),nullptr,0);
        ctx->PSSetShader(water.Get(),nullptr,0);
        ctx->DrawIndexed(rings*sectors*6,0,0);
        if(scene.y<32){
            ctx->VSSetShader(spray.Get(),nullptr,0);
            ctx->PSSetShader(sparkle.Get(),nullptr,0);
            ctx->OMSetDepthStencilState(readDepth.Get(),0);
            ctx->OMSetBlendState(add.Get(),nullptr,~0u);
            ctx->Draw(384*384*3,0);
            ctx->OMSetBlendState(nullptr,nullptr,~0u);
            ctx->OMSetDepthStencilState(nullptr,0);
        }
        ctx->OMSetRenderTargets(1,&target,nullptr);
        ctx->GenerateMips(hdr.view.Get());
        ctx->PSSetShaderResources(4,1,hdr.view.GetAddressOf());
        ctx->VSSetShader(screen.Get(),nullptr,0);
        ctx->PSSetShader(composite.Get(),nullptr,0);
        ctx->Draw(3,0);
        ctx->PSSetShaderResources(4,1,none);
    }
};
