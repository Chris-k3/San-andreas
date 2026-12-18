// reSA: los videos de inicio (Logo.mpg y GTAtitles.mpg, issues #4 y #14) en Android. Es el DirectShow del port de
// sa_modern (port/linux/movie/dshow_ffmpeg.cpp, GPL-3.0), que deja correr el reproductor de PC de osw_linux.cpp, con
// pl_mpeg (MIT, terceros/pl_mpeg) en lugar de FFmpeg: son MPEG-1 con sonido MP2, lo que pl_mpeg descodifica.
//
// Lo que en PC hacen los hilos de DirectShow se hace en PortDirectShowPump, que llama el bucle de mensajes: el sonido va a
// un bufer de DirectSound (OpenAL) que se rellena detras de su cursor, y ese cursor es el reloj del video; sin sonido, el
// reloj es el del sistema. El video se dibuja a 4:3 en el centro. Al acabar, EC_COMPLETE.
#include "platform/platform.h"

#include <windows.h>
#include <prerelease/dsound.h>
#include <prerelease/dshow.h>

#include <rwcore.h>

#define PL_MPEG_IMPLEMENTATION
#include "terceros/pl_mpeg/pl_mpeg.h"

#include <deque>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <time.h>
#include <unistd.h>
#include <vector>

extern "C" {
extern const CLSID CLSID_FilterGraph = {0xe436ebb3, 0x524f, 0x11ce, {0x9f, 0x53, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
extern const IID IID_IGraphBuilder = {0x56a868a9, 0x0ad4, 0x11ce, {0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
extern const IID IID_IMediaSeeking = {0x36b73880, 0xc2c8, 0x11cf, {0x8b, 0x46, 0x00, 0x80, 0x5f, 0x6c, 0xef, 0x60}};
extern const IID IID_IMediaControl = {0x56a868b1, 0x0ad4, 0x11ce, {0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
extern const IID IID_IMediaEventEx = {0x56a868c0, 0x0ad4, 0x11ce, {0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
extern const IID IID_IVideoWindow = {0x56a868b4, 0x0ad4, 0x11ce, {0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
}

#define E_ABORT_ ((HRESULT)0x80004004L)

namespace {

double MonotonicSeconds()
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec + now.tv_nsec / 1e9;
}

class Graph;
Graph *running;  // the graph PortDirectShowPump advances: the last one made (the game has one at a time)

class Graph : public IGraphBuilder, public IMediaControl, public IMediaEventEx, public IVideoWindow, public IMediaSeeking
{
    LONG refs;
    OAFilterState state;

    // the notify window (SetNotifyWindow) and the events for it
    OAHWND notifyWindow;
    long notifyMessage;
    bool notifyPending;
    std::deque<long> events;
    bool completed;

    // the splitter and the decoders
    plm_t *movie;
    bool videoEnded, haveDecoded;
    plm_frame_t *decoded;  // the next frame, not yet due (pl_mpeg's, good until the next one is decoded)
    std::vector<unsigned char> shown;  // the frame being shown, B, G, R, A
    int width, height;
    double frameTime, lastFrameEnd;

    // the video renderer
    OAHWND owner;
    RwRaster *raster;
    bool frameToDraw;

    // the sound renderer: decoded sound waiting for the buffer, 16-bit stereo at the stream's rate
    std::vector<unsigned char> pcm;
    size_t pcmRead;
    int sampleRate;
    LPDIRECTSOUND8 sound;
    LPDIRECTSOUNDBUFFER buffer;
    DWORD bufferSize;
    unsigned long long written, played, soundEnd;  // bytes given to the buffer, played from it, of the movie's sound
    DWORD lastCursor;

    // the clock without sound
    double wallStart, wallPausedAt, wallPaused;

public:
    Graph()
        : refs(1), state(State_Stopped), notifyWindow(0), notifyMessage(0), notifyPending(false), completed(false),
          movie(NULL), videoEnded(false), haveDecoded(false), decoded(NULL), width(0), height(0), frameTime(1.0 / 30.0),
          lastFrameEnd(0.0), owner(0), raster(NULL), frameToDraw(false), pcmRead(0), sampleRate(0), sound(NULL),
          buffer(NULL), bufferSize(0), written(0), played(0), soundEnd(0), lastCursor(0), wallStart(0.0),
          wallPausedAt(0.0), wallPaused(0.0)
    {
        running = this;
    }

    ~Graph()
    {
        if (running == this)
            running = NULL;
        if (buffer) {
            buffer->Stop();
            buffer->Release();
        }
        if (sound)
            sound->Release();
        if (raster)
            RwRasterDestroy(raster);
        if (movie)
            plm_destroy(movie);
    }

    // ---- IUnknown: one object for all the interfaces ----

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **object)
    {
        if (iid == IID_IUnknown || iid == IID_IGraphBuilder)
            *object = static_cast<IGraphBuilder *>(this);
        else if (iid == IID_IMediaControl)
            *object = static_cast<IMediaControl *>(this);
        else if (iid == IID_IMediaEventEx)
            *object = static_cast<IMediaEventEx *>(this);
        else if (iid == IID_IVideoWindow)
            *object = static_cast<IVideoWindow *>(this);
        else if (iid == IID_IMediaSeeking)
            *object = static_cast<IMediaSeeking *>(this);
        else {
            *object = NULL;
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() { return ++refs; }
    ULONG STDMETHODCALLTYPE Release()
    {
        ULONG left = --refs;
        if (!left)
            delete this;
        return left;
    }

    // ---- IGraphBuilder ----

    HRESULT STDMETHODCALLTYPE RenderFile(LPCWSTR wideFile, LPCWSTR)
    {
        if (movie)
            return E_FAIL;
        std::string name;
        for (const WCHAR *c = wideFile; *c; c++)
            name += (char)*c;
        std::string path = ResolvePath(name.c_str());
        movie = plm_create_with_filename(path.c_str());
        if (!movie) {
            fprintf(stderr, "video %s: no se puede abrir %s\n", name.c_str(), path.c_str());
            return VFW_E_NOT_FOUND;
        }
        if (!plm_probe(movie, 5000 * 1024) || plm_get_num_video_streams(movie) == 0 || plm_get_framerate(movie) <= 0) {
            fprintf(stderr, "video %s: no es un MPEG-1\n", name.c_str());
            plm_destroy(movie);
            movie = NULL;
            return E_FAIL;
        }
        width = plm_get_width(movie);
        height = plm_get_height(movie);
        frameTime = 1.0 / plm_get_framerate(movie);
        sampleRate = plm_get_num_audio_streams(movie) > 0 ? plm_get_samplerate(movie) : 0;
        plm_set_audio_enabled(movie, sampleRate > 0);
        fprintf(stderr, "video %s: %dx%d, %.2f fps, sonido %d Hz\n", name.c_str(), width, height, 1.0 / frameTime,
                sampleRate);
        return S_OK;
    }

    // ---- IMediaControl ----

    HRESULT STDMETHODCALLTYPE Run()
    {
        if (!movie)
            return E_FAIL;
        if (state == State_Running)
            return S_OK;
        if (state == State_Stopped && !sound && sampleRate > 0)
            OpenSoundRenderer();
        if (buffer) {
            if (!written)
                FillSoundBuffer();
            buffer->Play(0, 0, DSBPLAY_LOOPING);
        } else if (state == State_Stopped && wallStart == 0.0)
            wallStart = MonotonicSeconds();
        else
            wallPaused += MonotonicSeconds() - wallPausedAt;
        state = State_Running;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Pause()
    {
        if (state == State_Running) {
            if (buffer)
                buffer->Stop();
            else
                wallPausedAt = MonotonicSeconds();
        }
        state = State_Paused;
        return S_OK;
    }
    // stops where it is (the game releases the graph next)
    HRESULT STDMETHODCALLTYPE Stop()
    {
        Pause();
        state = State_Stopped;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetState(LONG, OAFilterState *out)
    {
        *out = state;
        return S_OK;
    }

    // ---- IMediaEventEx ----

    HRESULT STDMETHODCALLTYPE GetEvent(long *code, LONG_PTR *param1, LONG_PTR *param2, long)
    {
        if (events.empty())
            return E_ABORT_;
        *code = events.front();
        events.pop_front();
        *param1 = 0;
        *param2 = 0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE FreeEventParams(long, LONG_PTR, LONG_PTR) { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetNotifyWindow(OAHWND window, long message, LONG_PTR)
    {
        notifyWindow = window;
        notifyMessage = message;
        notifyPending = window && !events.empty();
        return S_OK;
    }

    // ---- IVideoWindow: the frames go to the owner's client area, whatever its size ----

    HRESULT STDMETHODCALLTYPE put_WindowStyle(long) { return S_OK; }
    HRESULT STDMETHODCALLTYPE put_Owner(OAHWND window)
    {
        owner = window;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE put_MessageDrain(OAHWND) { return S_OK; }
    HRESULT STDMETHODCALLTYPE SetWindowPosition(long, long, long, long) { return S_OK; }

    // ---- what DirectShow's threads do ----

    UINT Pump()
    {
        bool idle = true;
        if (state == State_Running && !completed) {
            if (buffer)
                FillSoundBuffer();
            idle = !AdvanceVideo();
            if (frameToDraw && owner) {
                DrawFrame();
                frameToDraw = false;
            }
            if (videoEnded && !haveDecoded && Clock() >= lastFrameEnd && (!buffer || played >= soundEnd)) {
                completed = true;
                if (buffer)
                    buffer->Stop();
                fprintf(stderr, "video acabado a los %.2f s\n", Clock());
                events.push_back(EC_COMPLETE);
                notifyPending = notifyWindow != 0;
            }
        }
        if (notifyPending) {
            notifyPending = false;
            return (UINT)notifyMessage;
        }
        // what the graph's threads would wait for: the next frame's time
        if (idle && state == State_Running && !completed)
            usleep(2000);
        return 0;
    }

private:
    // one MP2 frame's sound into pcm: false once there is no more
    bool DecodeSound()
    {
        plm_samples_t *samples = sampleRate ? plm_decode_audio(movie) : NULL;
        if (!samples)
            return false;
        size_t at = pcm.size();
        pcm.resize(at + samples->count * 4);
        short *out = (short *)&pcm[at];
        for (unsigned i = 0; i < samples->count * 2; i++) {
            float s = samples->interleaved[i] * 32767.0f;
            out[i] = (short)(s < -32768.0f ? -32768.0f : s > 32767.0f ? 32767.0f : s);
        }
        return true;
    }

    // takes the frames whose time has come, keeping the last of them to draw: true if there was one
    bool AdvanceVideo()
    {
        bool any = false;
        double now = Clock();
        for (;;) {
            if (!haveDecoded) {
                if (videoEnded || !(decoded = plm_decode_video(movie))) {
                    videoEnded = true;
                    break;
                }
                haveDecoded = true;
            }
            if (decoded->time > now)
                break;
            lastFrameEnd = decoded->time + frameTime;
            haveDecoded = false;
            // a frame already late for the next one isn't converted (but for the last)
            if (lastFrameEnd > now || !frameToDraw) {
                if (shown.empty())
                    shown.assign((size_t)width * height * 4, 255);
                plm_frame_to_bgra(decoded, &shown[0], width * 4);
                frameToDraw = true;
            }
            any = true;
        }
        return any;
    }

    // ---- the clock ----

    double Clock()
    {
        if (buffer)
            return (double)played / (sampleRate * 4);
        if (state == State_Running)
            return MonotonicSeconds() - wallStart - wallPaused;
        return wallPausedAt - wallStart - wallPaused;
    }

    // ---- the sound renderer ----

    void OpenSoundRenderer()
    {
        if (FAILED(DirectSoundCreate8(NULL, &sound, NULL))) {
            sound = NULL;
            return;
        }
        WAVEFORMATEX wave;
        memset(&wave, 0, sizeof(wave));
        wave.wFormatTag = WAVE_FORMAT_PCM;
        wave.nChannels = 2;
        wave.nSamplesPerSec = sampleRate;
        wave.wBitsPerSample = 16;
        wave.nBlockAlign = 4;
        wave.nAvgBytesPerSec = sampleRate * 4;
        DSBUFFERDESC desc;
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        desc.dwFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_GLOBALFOCUS;
        desc.dwBufferBytes = bufferSize = sampleRate * 4 * 2;
        desc.lpwfxFormat = &wave;
        if (FAILED(sound->CreateSoundBuffer(&desc, &buffer, NULL))) {
            buffer = NULL;
            sound->Release();
            sound = NULL;
        }
    }

    // what has played since the last look, then the buffer filled up to a little behind its play cursor: the movie's
    // sound while there is some, then silence
    void FillSoundBuffer()
    {
        DWORD cursor;
        buffer->GetCurrentPosition(&cursor, NULL);
        played += (cursor + bufferSize - lastCursor) % bufferSize;
        lastCursor = cursor;
        if (played > written)  // it caught up with what it was given (the decoder was late): go on from there
            written = played;

        unsigned long long room = bufferSize - 4096 - (written - played);
        while (room >= 4) {
            size_t have = pcm.size() - pcmRead;
            if (!have && DecodeSound())
                continue;
            DWORD at = (DWORD)(written % bufferSize);
            DWORD bytes = (DWORD)(room < bufferSize - at ? room : bufferSize - at);
            LPVOID audio1, audio2;
            DWORD bytes1, bytes2;
            if (FAILED(buffer->Lock(at, bytes, &audio1, &bytes1, &audio2, &bytes2, 0)))
                break;
            if (have) {
                if (bytes1 > have)
                    bytes1 = (DWORD)have;
                memcpy(audio1, &pcm[pcmRead], bytes1);
                pcmRead += bytes1;
                soundEnd = written + bytes1;
                if (pcmRead == pcm.size()) {
                    pcm.clear();
                    pcmRead = 0;
                }
            } else
                memset(audio1, 0, bytes1);
            buffer->Unlock(audio1, bytes1, NULL, 0);
            written += bytes1;
            room -= bytes1;
        }
    }

    // ---- the video renderer ----

    void DrawFrame()
    {
        RwCamera *camera = PortMainCamera();
        if (!camera)
            return;
        if (!raster) {
            raster = RwRasterCreate(width, height, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
            if (!raster)
                return;
        }
        RwUInt8 *pixels = RwRasterLock(raster, 0, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH);
        if (pixels) {
            int stride = RwRasterGetStride(raster);
            for (int y = 0; y < height; y++)
                memcpy(pixels + y * stride, &shown[(size_t)y * width * 4], width * 4);
            RwRasterUnlock(raster);
        }

        RwRaster *target = RwCameraGetRaster(camera);
        float screen = (float)RwRasterGetWidth(target), bottom = (float)RwRasterGetHeight(target);
        float wide = bottom * 4.0f / 3.0f < screen ? bottom * 4.0f / 3.0f : screen;
        float left = (screen - wide) * 0.5f, right = left + wide;
        RwRGBA black = {0, 0, 0, 255};
        RwCameraClear(camera, &black, rwCAMERACLEARIMAGE | rwCAMERACLEARZ);
        if (!RwCameraBeginUpdate(camera))
            return;
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, raster);

        float z = RwIm2DGetNearScreenZ(), recipZ = 1.0f / RwCameraGetNearClipPlane(camera);
        RwIm2DVertex quad[4];
        const float corners[4][4] = {{left, 0, 0, 0}, {left, bottom, 0, 1}, {right, bottom, 1, 1}, {right, 0, 1, 0}};
        for (int i = 0; i < 4; i++) {
            RwIm2DVertexSetScreenX(&quad[i], corners[i][0]);
            RwIm2DVertexSetScreenY(&quad[i], corners[i][1]);
            RwIm2DVertexSetScreenZ(&quad[i], z);
            RwIm2DVertexSetCameraZ(&quad[i], RwCameraGetNearClipPlane(camera));
            RwIm2DVertexSetRecipCameraZ(&quad[i], recipZ);
            RwIm2DVertexSetU(&quad[i], corners[i][2], recipZ);
            RwIm2DVertexSetV(&quad[i], corners[i][3], recipZ);
            RwIm2DVertexSetIntRGBA(&quad[i], 255, 255, 255, 255);
        }
        RwIm2DRenderPrimitive(rwPRIMTYPETRIFAN, quad, 4);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwCameraEndUpdate(camera);
        // at the refresh, as the game's own frames (osw_linux.cpp's PlayFlipFlags): never torn. A movie's 25 or 30
        // frames a second are below any display's refresh, so the flip doesn't hold the next frame back
        RwCameraShowRaster(camera, (void *)owner, rwRASTERFLIPWAITVSYNC);
    }
};

}  // namespace

// COM's object creation: the filter graph manager is the one class there is
extern "C" HRESULT WINAPI CoCreateInstance(REFCLSID clsid, IUnknown *, DWORD, REFIID iid, LPVOID *object)
{
    *object = NULL;
    if (clsid != CLSID_FilterGraph)
        return REGDB_E_CLASSNOTREG;
    Graph *graph = new Graph;
    HRESULT result = graph->QueryInterface(iid, object);
    graph->Release();
    return result;
}

UINT PortDirectShowPump() { return running ? running->Pump() : 0; }
