// ======================================================================
// \title  ImageRenderer.hpp
// \brief  Image of one simulated camera: a function of the Table 5 values
// ======================================================================
#ifndef BLACKFLY_CAMSIM_IMAGE_RENDERER_HPP
#define BLACKFLY_CAMSIM_IMAGE_RENDERER_HPP

#include <Fw/FPrimeBasicTypes.hpp>

namespace Blackfly {
namespace CamSim {

//! The values an image depends on (Table 5)
struct ImageParams {
    U32 slot;
    U64 blockId;
    U64 timestampNs;
    U32 pixelFormat;
    U32 width;
    U32 height;
    U32 offsetX;
    U32 offsetY;
    bool reverseX;
    bool reverseY;
};

//! Scenes of Table 13
enum SceneKind : U8 { SCENE_DEFAULT = 0, SCENE_RAMP = 1, SCENE_FLAT = 2, SCENE_NOISE = 3 };

//! The scene of an image and the values its samples depend on
struct SceneParams {
    SceneKind kind;
    U32 flatUs;      //!< X of flat_<X>
    U32 exposureUs;  //!< exposure time applied to the image
    I32 gainRaw;     //!< Gain register value applied to the image
    U32 black;       //!< black level as a sample value
};

//! A rectangle of the image: [x0, x1) by [y0, y1)
struct ImageRect {
    U32 x0;
    U32 y0;
    U32 x1;
    U32 y1;
};

class ImageRenderer {
  public:
    static const U32 MAX_WIDTH = 5320;
    static const U32 MAX_HEIGHT = 4600;
    static const U32 MAX_IMAGE_BYTES = MAX_WIDTH * MAX_HEIGHT * 3;
    static const U32 MAX_PERIOD = 272;  //!< background period of slot 11: 96 + 16 * 11
    static const U32 STAMP_LINES = 3;
    static const U32 STAMP_COLUMNS = 13;
    static const U32 STAMP_MARGIN = 8;

    //! Palette indexes of a pixel before it is encoded in the pixel format
    enum Ink : U8 { INK_BACK_A = 0, INK_BACK_B = 1, INK_MASCOT = 2, INK_STAMP_DARK = 3, INK_STAMP_LIGHT = 4, INK_COUNT = 5 };

    ImageRenderer();

    //! \param image buffer of MAX_IMAGE_BYTES (not owned)
    void init(U32 slot, U8* image);

    //! Draw the image of `params` into the buffer. \return payload size in bytes
    //! The size must be within the sensor and the format one of the six rendered ones.
    U32 render(const ImageParams& params);

    //! Draw a scene other than `default` into the buffer, in BayerRG12p or BayerRG16. \return image bytes
    U32 renderScene(const ImageParams& params, const SceneParams& scene);

    //! Whether a scene is served in a pixel format: the 12-bit ones
    static bool sceneFormat(U32 pixelFormat);

    //! Sample value of the flat scene, limited to 4095
    static U32 flatSample(const SceneParams& scene);
    //! Sample value of the ramp scene at an index of the sample in the image, limited to 4095
    static U32 rampSample(const SceneParams& scene, U64 index);
    //! Gain factor of a Gain register value: 10^(dB / 20)
    static F64 gainFactor(I32 gainRaw);

    //! Forget the last image: the next render draws every pixel
    void invalidate() { this->m_valid = false; }

    //! Dot size of the stamp for an image width
    static U32 stampDot(U32 width);
    //! Stamp box of an image, cut at the image edge
    static ImageRect stampBox(U32 width, U32 height);
    //! Where the mascot is in the image, cut at the image edge
    static ImageRect mascotBox(const ImageParams& params);
    //! Red, green, blue of an ink of a slot
    static void inkColour(U32 slot, Ink ink, U8 rgb[3]);
    //! Background ink at a sensor position
    static Ink backgroundInk(U32 slot, U32 sensorX, U32 sensorY);

  private:
    void buildTile();
    void buildStampText(const ImageParams& params);
    void drawBackground(const ImageParams& params);
    void drawRect(const ImageParams& params, const ImageRect& rect, bool overlays);
    void fillLine(const ImageParams& params, U32 y, U32 x0, U32 x1, bool overlays);
    void encodeLine(const ImageParams& params, U32 y, U32 x0, U32 x1);
    static U32 bytesPerGroup(U32 pixelFormat);

    U8* m_image;
    U32 m_slot;
    bool m_valid;
    ImageParams m_last;
    ImageRect m_lastMascot;
    U8 m_tile[MAX_PERIOD * MAX_PERIOD];       //!< background inks of one period
    U8 m_line[MAX_WIDTH];                     //!< inks of the row being drawn
    U8 m_stampRow[MAX_WIDTH];                 //!< stamp inks of the dot row being drawn
    U32 m_stampRowIndex;                      //!< dot row m_stampRow holds
    char m_text[STAMP_LINES][STAMP_COLUMNS + 1];
    U16 m_mascot[16];                         //!< the slot's drawing, bit 15 leftmost
    U8 m_value[INK_COUNT][3];                 //!< red, green, blue of each ink
    U8 m_grey[INK_COUNT];
    bool m_flatValid;                         //!< the buffer holds the flat image of m_flatSample
    U32 m_flatSample;
    U16 m_ramp[4096];                         //!< ramp value of each index modulo 4096, for one image
};

}  // namespace CamSim
}  // namespace Blackfly

#endif
