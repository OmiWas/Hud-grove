// HUD Omi Was v1.0 (GTA SA 2.10 arm64): vida, escudo y cuadro de armas
#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdint.h>
#include <stdio.h>

MYMOD(com.grove.hud, OmiWasHud, 1.0, OmiWas)

struct CRect { float left, top, right, bottom; };
struct CRGBA { uint8_t r, g, b, a; };
struct RwImagen { int flags, ancho, alto, prof, stride; uint8_t* pixeles; void* paleta; };
struct Pieza { float aspecto, ini, fin; void* relleno; void* contorno; };

static void (*Dibujar)(void* sprite, const CRect&, const CRGBA&);
static void (*DibujarUV)(void* sprite, const CRect&, const CRGBA&, float, float, float, float, float, float, float, float);
static RwImagen* (*CrearImagen)(int, int, int);
static RwImagen* (*ReservarPixeles)(RwImagen*);
static int (*FormatoRaster)(RwImagen*, int, int*, int*, int*, int*);
static void* (*CrearRaster)(int, int, int, int);
static void* (*CopiarARaster)(void*, RwImagen*);
static void* (*CrearTextura)(void*);
static int (*BorrarImagen)(RwImagen*);

static Pieza piezas[3]; // 0 arma, 1 vida, 2 escudo
static int estado = 0;  // 0 sin cargar, 1 listo, -1 fallo
static int barra = 0;   // que barra esta dibujando el juego (1 vida, 2 escudo)

static void* LeerTextura(FILE* f, int tw, int th)
{
    RwImagen* im = CrearImagen(tw, th, 32);
    if(!im || !ReservarPixeles(im)) return nullptr;
    for(int fila = 0; fila < th; ++fila)
        if(fread(im->pixeles + (th - 1 - fila) * im->stride, 4, tw, f) != (size_t)tw) return nullptr;
    int w, h, d, formato;
    FormatoRaster(im, 4, &w, &h, &d, &formato);
    void* raster = CrearRaster(w, h, d, formato);
    if(!raster) return nullptr;
    CopiarARaster(raster, im);
    BorrarImagen(im);
    return CrearTextura(raster);
}

static bool Cargar()
{
    FILE* f = fopen("/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa/files/hud.dat", "rb");
    if(!f) f = fopen("/storage/emulated/0/Android/data/com.rockstargames.gtasa/files/hud.dat", "rb");
    if(!f) { logger->Error("No encuentro files/hud.dat"); return false; }
    for(int i = 0; i < 3; ++i)
    {
        float m[3]; int t[2];
        if(fread(m, 4, 3, f) != 3 || fread(t, 4, 2, f) != 2) { fclose(f); return false; }
        piezas[i] = { m[0], m[1], m[2], LeerTextura(f, t[0], t[1]), LeerTextura(f, t[0], t[1]) };
        if(!piezas[i].relleno || !piezas[i].contorno) { fclose(f); return false; }
    }
    fclose(f);
    return true;
}

static bool Listo()
{
    if(estado == 0) estado = Cargar() ? 1 : -1;
    return estado == 1;
}

// Dibuja la barra donde iria la original, recortando el relleno segun el valor
static void MiBarra(Pieza& p, float x, float y, float ancho, float alto, float valor)
{
    if(valor < 0) valor = 0;
    if(valor > 100) valor = 100;
    float w = ancho * 1.25f, h = w / p.aspecto;
    float izq = x + ancho / 2 - w / 2, arr = y + alto / 2 - h / 2;
    float f = p.ini + (p.fin - p.ini) * valor / 100.0f;
    CRGBA blanco = { 255, 255, 255, 255 };
    CRect lleno = { izq, arr, izq + w * f, arr + h };
    if(valor > 0) DibujarUV(&p.relleno, lleno, blanco, 0, 0, f, 0, 0, 1, f, 1);
    CRect todo = { izq, arr, izq + w, arr + h };
    Dibujar(&p.contorno, todo, blanco);
}

DECL_HOOKv(BarraJuego, float x, float y, uint16_t w, uint8_t h, float valor,
           int8_t a, uint8_t b, uint8_t c, uint64_t c1, uint64_t c2)
{
    if(barra != 0 && Listo())
    {
        MiBarra(piezas[barra], x, y, w, h, valor);
        return;
    }
    BarraJuego(x, y, w, h, valor, a, b, c, c1, c2);
}

DECL_HOOKv(Vida, void* self, int jugador, float alfa)
{
    barra = 1;
    Vida(self, jugador, alfa);
    barra = 0;
}

DECL_HOOKv(Escudo, void* self, int jugador, float alfa)
{
    barra = 2;
    Escudo(self, jugador, alfa);
    barra = 0;
}

DECL_HOOKv(Arma, void* self, void* ped, float l, float t, float r, float b, float alfa)
{
    if(!Listo()) { Arma(self, ped, l, t, r, b, alfa); return; }
    float cx = (l + r) / 2, cy = (t + b) / 2;
    float mx = (r - l) / 2, my = (b - t) / 2;
    if(mx < 0) mx = -mx;
    if(my < 0) my = -my;
    CRect marco = { cx - mx * 1.15f, cy - my * 1.15f, cx + mx * 1.15f, cy + my * 1.15f };
    CRGBA blanco = { 255, 255, 255, 255 };
    Dibujar(&piezas[0].relleno, marco, blanco);
    // el icono del arma un poco mas chico, para que quepa dentro
    Arma(self, ped, cx + (l - cx) * 0.8f, cy + (t - cy) * 0.8f, cx + (r - cx) * 0.8f, cy + (b - cy) * 0.8f, alfa);
    Dibujar(&piezas[0].contorno, marco, blanco);
}

#define BUSCAR(var, nombre) var = (decltype(+(var)))aml->GetSym(juego, nombre); \
    if(!var) { logger->Error("Falta " nombre); return; }

extern "C" void OnModLoad()
{
    logger->SetTag("OmiWasHud");
    void* juego = aml->GetLibHandle("libGTASA.so");
    if(!juego) return;

    BUSCAR(Dibujar, "_ZN9CSprite2d4DrawERK5CRectRK5CRGBA")
    BUSCAR(DibujarUV, "_ZN9CSprite2d4DrawERK5CRectRK5CRGBAffffffff")
    BUSCAR(CrearImagen, "_Z13RwImageCreateiii")
    BUSCAR(ReservarPixeles, "_Z21RwImageAllocatePixelsP7RwImage")
    BUSCAR(FormatoRaster, "_Z23RwImageFindRasterFormatP7RwImageiPiS1_S1_S1_")
    BUSCAR(CrearRaster, "_Z14RwRasterCreateiiii")
    BUSCAR(CopiarARaster, "_Z20RwRasterSetFromImageP8RwRasterP7RwImage")
    BUSCAR(CrearTextura, "_Z15RwTextureCreateP8RwRaster")
    BUSCAR(BorrarImagen, "_Z14RwImageDestroyP7RwImage")

    uintptr_t chart = aml->GetSym(juego, "_ZN9CSprite2d12DrawBarChartEffthfahh5CRGBAS0_");
    uintptr_t vida = aml->GetSym(juego, "_ZN17CWidgetPlayerInfo15RenderHealthBarEif");
    uintptr_t escudo = aml->GetSym(juego, "_ZN17CWidgetPlayerInfo14RenderArmorBarEif");
    uintptr_t arma = aml->GetSym(juego, "_ZN17CWidgetPlayerInfo14DrawWeaponIconEP4CPed5CRectf");
    if(!chart || !vida || !escudo || !arma) { logger->Error("Faltan funciones del HUD"); return; }

    HOOK(BarraJuego, chart);
    HOOK(Vida, vida);
    HOOK(Escudo, escudo);
    HOOK(Arma, arma);
    logger->Info("HUD Omi Was 1.0 cargado");
}
