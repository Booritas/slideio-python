// This file is part of slideio project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution and at http://slideio.com/license.html.
#include "pyslide.hpp"
#include "pyglobals.hpp"
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/chrono.h>

#include "pyconverter.hpp"
#include "pytransformation.hpp"
#include "slideio/converter/converterparameters.hpp"
#include <slideio/transformer/wrappers.hpp>
#include <slideio/transformer/colorspace.hpp>
#include <slideio/transformer/transformationtype.hpp>
#include <slideio/transformer/stainpreset.hpp>
#include <slideio/transformer/stainseparationwrap.hpp>
#include <slideio/core/colorprofile.hpp>

namespace py = pybind11;

PYBIND11_MODULE(slideiopybind, m) {
    m.doc() = R"delimiter(
        Module for reading of medical images.
    )delimiter";
    m.def("open_slide", &pyOpenSlide,
        py::arg("file_path"),
        py::arg("driver_id"),
        py::arg("options") = std::map<std::string, std::string>(),
        "Opens an image slide. Returns Slide object. options: driver-namespaced open options, "
        "e.g. {'mrxs.crop_to_content': 'false'}.");
    m.def("set_log_level", &pySetLogLevel,
        py::arg("log_level"),
        "Sets log level for the library.");
    m.def("get_driver_ids", &pyGetDriverIDs,
        "Returns list of driver ids");
    m.def("get_version", &pyGetVersion,
            "Returns library version");
    m.def("convert_scene", &pyConvertFile,
        py::arg("scene"),
        py::arg("parameters"),
        py::arg("file_path"));
    m.def("convert_scene_ex", &pyConvertFileEx,
        py::arg("scene"),
        py::arg("parameters"),
        py::arg("file_path"),
        py::arg("callback"));
    m.def("transform_scene", &pyTransformScene,
        py::arg("scene"),
        py::arg("parameters"));
    py::class_<PySlide, std::shared_ptr<PySlide>>(m, "Slide")
        .def("get_scene", &PySlide::getScene, py::arg("index"), "Returns a Scene object by index")
        .def("get_scene_by_name", &PySlide::getSceneByName, py::arg("scene_name"), "Returns a Scene object by name")
        .def("get_aux_image", &PySlide::getAuxImage, py::arg("image_name"), "Returns an auxiliary image object by name")
        .def("get_aux_image_names", &PySlide::getAuxImageNames, "Returns list of aux images")
        .def_property_readonly("num_scenes", &PySlide::getNumScenes, "Number of scenes in the slide")
        .def_property_readonly("num_aux_images", &PySlide::getNumAuxImages, "Number of auxiliary images")
        .def_property_readonly("raw_metadata", &PySlide::getRawMetadata, "Slide raw metadata")
        .def_property_readonly("metadata_format", &PySlide::getMetadataFormat, "Metadata format")
        .def_property_readonly("metadata", &PySlide::getMetadata, "Slide metadata as a tree of dictionaries, lists and scalar values")
        .def_property_readonly("file_path", &PySlide::getFilePath, "File path to the image")
        .def("__repr__", &PySlide::toString);
    py::class_<PyScene, std::shared_ptr<PyScene>>(m, "Scene")
        .def_property_readonly("name", &PyScene::getName, "Scene name")
        .def_property_readonly("resolution", &PyScene::getResolution, "Scene resolution in x and y directions")
        .def_property_readonly("z_resolution", &PyScene::getZSliceResolution, "Scene resolution in z direction")
        .def_property_readonly("t_resolution", &PyScene::getTFrameResolution, "Time frame resolution")
        .def_property_readonly("magnification", &PyScene::getMagnification, "Scanning magnification")
        .def_property_readonly("acquisition_time", &PyScene::getAcquisitionTime,
             "Acquisition start in seconds since 1970-01-01T00:00:00Z, 0 if unknown")
        .def_property_readonly("has_plane_timestamps", &PyScene::hasPlaneTimestamps,
             "True if every plane of the scene has a timestamp")
        .def_property_readonly("num_z_slices", &PyScene::getNumZSlices, "Number of slices in z direction")
        .def_property_readonly("num_t_frames", &PyScene::getNumTFrames, "Number of time frames")
        .def_property_readonly("compression", &PyScene::getCompression, "Compression type")
        .def_property_readonly("file_path", &PyScene::getFilePath, "File path to the scene")
        .def_property_readonly("rect", &PyScene::getRect, "Scene rectangle")
        .def_property_readonly("num_channels", &PyScene::getNumChannels, "Number of channels in the scene")
        .def_property_readonly("num_aux_images", &PyScene::getNumAuxImages, "Number of auxiliary images")
        .def_property_readonly("metadata_format", &PyScene::getMetadataFormat, "Metadata format")
        .def_property_readonly("metadata", &PyScene::getMetadata, "Scene metadata as a tree of dictionaries, lists and scalar values")
        .def("get_raw_metadata", &PyScene::getRawMetadata, "Scene raw metadata")
        .def("get_color_profile", &PyScene::getColorProfile,
             "Raw ICC profile bytes embedded in the scene, or None if it carries none")
        .def("get_color_profile_info", &PyScene::getColorProfileInfo,
             "Parsed ICC header of the scene colour profile")
        .def("get_channel_significant_bits", &PyScene::getChannelSignificantBits,
             py::arg("index"),
             "Native significant bits of a channel by index; 0 when unknown")
        .def("get_plane_timestamp", &PyScene::getPlaneTimestamp,
             py::arg("t_frame"), py::arg("channel"), py::arg("z_slice"),
             "Seconds from the scene acquisition origin to the given plane; "
             "0 if the scene has no plane timestamps or an index is out of range")
        .def("get_channel_data_type", &PyScene::getChannelDataType, py::arg("index"), "Returns datatype of a channel by index")
        .def("get_channel_name", &PyScene::getChannelName, py::arg("index"), "Returns channel name (if any)")
        .def("get_aux_image", &PyScene::getAuxImage, py::arg("image_name"), "Returns an auxiliary image object by name")
        .def("get_aux_image_names", &PyScene::getAuxImageNames, "Returns list of aux images")
        .def("_native_handle", [](std::shared_ptr<PyScene> self) {
                // The aliasing constructor points at the slideio::Scene but owns the PyScene,
                // which holds the scene and its slide: the capsule keeps both alive.
                auto* handle = new std::shared_ptr<slideio::Scene>(self, extractScene(self).get());
                return py::capsule(handle, "slideio.Scene", [](PyObject* capsule) {
                    delete static_cast<std::shared_ptr<slideio::Scene>*>(
                        PyCapsule_GetPointer(capsule, "slideio.Scene"));
                });
            },
            "INTERNAL, for slideio-processor; not part of the public API. Returns a PyCapsule named "
            "'slideio.Scene' whose pointer is a heap-allocated std::shared_ptr<slideio::Scene>, freed by "
            "the capsule destructor with delete. The pointer shares ownership with this scene, so the scene "
            "and its slide stay valid while the pointer is held. Every call returns a new capsule.")
        .def_property_readonly("num_zoom_levels", &PyScene::getNumZoomLevels, "Number of levels in the scene image pyramid")
        .def("get_zoom_level_info", &PyScene::getZoomLevelInfo, py::arg("index"), "Returns zoom level info by index")
        .def("read_block", &PyScene::readBlock,
            py::arg("rect") = std::tuple<int, int, int, int>(0, 0, 0, 0),
            py::arg("size") = std::tuple<int, int>(0, 0),
            py::arg("channel_indices") = std::vector<int>(),
            py::arg("slices") = std::tuple<int, int>(0, 1),
            py::arg("frames") = std::tuple<int, int>(0, 1),
            R"del(
            Reads rectangular block of the scene with optional rescaling.

            Args:
                rect: block rectangle, defined as a tuple (x, y, width, height), where x,y - pixel coordinates of the left top corner of the block, width, height - block width and height
                size: size of the block after rescaling (0,0) - no scaling.
                channel_indices: array of channel indices to be retrieved. [] - all channels.
                slices: range of z slices (first, last+1) to be retrieved. (0,3) for 0,1,2 slices. (0,0) for the first slice only.
                frames: range of time frames (first, last+1) to be retrieved.

            Returns:
                numpy array with pixel values
            )del"
        )
        .def("read_block_from_level", &PyScene::readBlockFromLevel,
            py::arg("level"),
            py::arg("rect") = std::tuple<int, int, int, int>(0, 0, 0, 0),
            py::arg("size") = std::tuple<int, int>(0, 0),
            py::arg("channel_indices") = std::vector<int>(),
            py::arg("slices") = std::tuple<int, int>(0, 1),
            py::arg("frames") = std::tuple<int, int>(0, 1),
            R"del(
            Reads a rectangular block from an explicitly selected zoom level.

            Unlike read_block, this method reads from the level you name and no other, and
            the rectangle is given in that level's own pixel coordinates. Use it when you
            already know which level you want -- a tiled viewer, for instance -- so that no
            coordinate conversion and no implicit level selection happen on the way.

            Args:
                level: index of the zoom level, in range(scene.num_zoom_levels).
                rect: block rectangle in the coordinate system of the level, as a tuple (x, y, width, height). A width or height of 0 extends to the edge of the level. Parts of the rectangle outside the level are filled with the background value.
                size: size of the block after rescaling. (0,0) - no scaling, native level pixels. Rescaling is performed from the named level only.
                channel_indices: array of channel indices to be retrieved. [] - all channels.
                slices: range of z slices (first, last+1) to be retrieved.
                frames: range of time frames (first, last+1) to be retrieved.

            Returns:
                numpy array with pixel values
            )del"
        )
        .def("__repr__", &PyScene::toString);
    py::enum_<slideio::MetadataFormat>(m, "MetadataFormat")
        .value("None", slideio::MetadataFormat::None)
        .value("Unknown", slideio::MetadataFormat::Unknown)
        .value("XML", slideio::MetadataFormat::XML)
        .value("JSON", slideio::MetadataFormat::JSON)
        .value("TEXT", slideio::MetadataFormat::Text)
        .export_values();
    py::enum_<slideio::Compression>(m, "Compression")
        .value("Unknown", slideio::Compression::Unknown)
        .value("Uncompressed", slideio::Compression::Uncompressed)
        .value("Jpeg", slideio::Compression::Jpeg)
        .value("JpegXR", slideio::Compression::JpegXR)
        .value("Png", slideio::Compression::Png)
        .value("Jpeg2000", slideio::Compression::Jpeg2000)
        .value("LZW", slideio::Compression::LZW)
        .value("HuffmanRL", slideio::Compression::HuffmanRL)
        .value("CCITT_T4", slideio::Compression::CCITT_T4)
        .value("CCITT_T6", slideio::Compression::CCITT_T6)
        .value("JpegOld", slideio::Compression::JpegOld)
        .value("Zlib", slideio::Compression::Zlib)
        .value("JBIG85", slideio::Compression::JBIG85)
        .value("JBIG43", slideio::Compression::JBIG43)
        .value("NextRLE", slideio::Compression::NextRLE)
        .value("PackBits", slideio::Compression::PackBits)
        .value("ThunderScanRLE", slideio::Compression::ThunderScanRLE)
        .value("RasterPadding", slideio::Compression::RasterPadding)
        .value("RLE_LW", slideio::Compression::RLE_LW)
        .value("RLE_HC", slideio::Compression::RLE_HC)
        .value("RLE_BL", slideio::Compression::RLE_BL)
        .value("PKZIP", slideio::Compression::PKZIP)
        .value("KodakDCS", slideio::Compression::KodakDCS)
        .value("JBIG", slideio::Compression::JBIG)
        .value("NikonNEF", slideio::Compression::NikonNEF)
        .value("JBIG2", slideio::Compression::JBIG2)
        .value("GIF", slideio::Compression::GIF)
        .value("BIGGIF", slideio::Compression::BIGGIF)
        .export_values();
    py::class_<slideio::Rect>(m, "Rectangle")
        .def_readwrite("x", &slideio::Rect::x)
        .def_readwrite("y", &slideio::Rect::y)
        .def_readwrite("width", &slideio::Rect::width)
        .def_readwrite("height", &slideio::Rect::height);
    py::class_<slideio::Range>(m, "Range")
        .def_readwrite("start", &slideio::Range::start)
        .def_readwrite("end", &slideio::Range::end)
        .def_property_readonly("size", &slideio::Range::size);
    py::enum_<slideio::converter::ImageFormat>(m, "ImageFormat")
        .value("Unknown", slideio::converter::ImageFormat::Unknown)
        .value("SVS", slideio::converter::ImageFormat::SVS)
        .value("OMETIFF", slideio::converter::ImageFormat::OME_TIFF)
        .export_values();
    py::class_<slideio::converter::ConverterParameters>(m, "ConverterParameters")
        .def_property_readonly("format", &slideio::converter::ConverterParameters::getFormat, "Format of output file")
        .def_property("rect", &slideio::converter::ConverterParameters::getRect, &slideio::converter::ConverterParameters::setRect, "Scene region")
        .def_property("z_slice_range", &slideio::converter::ConverterParameters::getSliceRange, &slideio::converter::ConverterParameters::setSliceRange, "Z slice range")
        .def_property("t_frame_range", &slideio::converter::ConverterParameters::getTFrameRange, &slideio::converter::ConverterParameters::setTFrameRange, "Time frame range")
        .def_property("tile_batch_size", &slideio::converter::ConverterParameters::getTileBatchSize, &slideio::converter::ConverterParameters::setTileBatchSize, "Tile batch size");
    py::class_<slideio::converter::SVSConverterParameters, slideio::converter::ConverterParameters>(m, "SVSParameters")
        .def_property("tile_width", &slideio::converter::SVSConverterParameters::getTileWidth, &slideio::converter::SVSConverterParameters::setTileWidth, "Width of tiles in pixels")
        .def_property("tile_height", &slideio::converter::SVSConverterParameters::getTileHeight, &slideio::converter::SVSConverterParameters::setTileHeight, "Height of tiles in pixels")
        .def_property("num_zoom_levels", &slideio::converter::SVSConverterParameters::getNumZoomLevels, &slideio::converter::SVSConverterParameters::setNumZoomLevels, "Number of zoom levels")
        .def_property_readonly("encoding", &slideio::converter::SVSConverterParameters::getEncoding, "Tile encoding parameters");
    py::class_<slideio::converter::SVSJpegConverterParameters, slideio::converter::SVSConverterParameters, slideio::converter::ConverterParameters>(m, "SVSJpegParameters")
        .def(py::init<>())
        .def_property("quality", &slideio::converter::SVSJpegConverterParameters::getQuality, &slideio::converter::SVSJpegConverterParameters::setQuality, "Quality of JPEG encoding");
    py::class_<slideio::converter::SVSJp2KConverterParameters, slideio::converter::SVSConverterParameters, slideio::converter::ConverterParameters>(m, "SVSJp2KParameters")
        .def(py::init<>())
        .def_property("compression_rate", &slideio::converter::SVSJp2KConverterParameters::getCompressionRate, &slideio::converter::SVSJp2KConverterParameters::setCompressionRate, "Compression rate of JPEG200 encoding");
    py::class_<slideio::converter::OMETIFFConverterParameters, slideio::converter::ConverterParameters>(m, "OMETIFFParameters")
        .def_property("tile_width", &slideio::converter::OMETIFFConverterParameters::getTileWidth, &slideio::converter::OMETIFFConverterParameters::setTileWidth, "Width of tiles in pixels")
        .def_property("tile_height", &slideio::converter::OMETIFFConverterParameters::getTileHeight, &slideio::converter::OMETIFFConverterParameters::setTileHeight, "Height of tiles in pixels")
        .def_property("num_zoom_levels", &slideio::converter::OMETIFFConverterParameters::getNumZoomLevels, &slideio::converter::OMETIFFConverterParameters::setNumZoomLevels, "Number of zoom levels")
        .def_property_readonly("encoding", &slideio::converter::OMETIFFConverterParameters::getEncoding, "Tile encoding parameters");
    py::class_<slideio::converter::OMETIFFJpegConverterParameters, slideio::converter::OMETIFFConverterParameters, slideio::converter::ConverterParameters>(m, "OMETIFFJpegParameters")
        .def(py::init<>())
        .def_property("quality", &slideio::converter::OMETIFFJpegConverterParameters::getQuality, &slideio::converter::OMETIFFJpegConverterParameters::setQuality, "Quality of JPEG encoding");
    py::class_<slideio::converter::OMETIFFJp2KConverterParameters, slideio::converter::OMETIFFConverterParameters, slideio::converter::ConverterParameters>(m, "OMETIFFJp2KParameters")
        .def(py::init<>())
        .def_property("compression_rate", &slideio::converter::OMETIFFJp2KConverterParameters::getCompressionRate, &slideio::converter::OMETIFFJp2KConverterParameters::setCompressionRate, "Compression rate of JPEG200 encoding");
    // Registered before the classes whose "type" property returns it: without
    // this every Transformation.type read raises
    // "TypeError: Unregistered type : slideio::TransformationType".
    py::enum_<slideio::TransformationType>(m, "TransformationType")
        .value("Unknown", slideio::TransformationType::Unknown)
        .value("ColorTransformation", slideio::TransformationType::ColorTransformation)
        .value("GaussianBlurFilter", slideio::TransformationType::GaussianBlurFilter)
        .value("MedianBlurFilter", slideio::TransformationType::MedianBlurFilter)
        .value("SobelFilter", slideio::TransformationType::SobelFilter)
        .value("ScharrFilter", slideio::TransformationType::ScharrFilter)
        .value("LaplacianFilter", slideio::TransformationType::LaplacianFilter)
        .value("BilateralFilter", slideio::TransformationType::BilateralFilter)
        .value("CannyFilter", slideio::TransformationType::CannyFilter)
        .value("ColorManagement", slideio::TransformationType::ColorManagement)
        .value("StainSeparation", slideio::TransformationType::StainSeparation);
    py::class_<slideio::TransformationWrapper>(m, "Transformation")
        .def_property_readonly("type", &slideio::TransformationWrapper::getType, "Type of transformation");
    py::class_<slideio::ColorTransformationWrap, slideio::TransformationWrapper>(m, "ColorTransformation")
        .def(py::init<>())
        .def_property_readonly("type", &slideio::ColorTransformationWrap::getType, "Type of transformation")
        .def_property("color_space", &slideio::ColorTransformationWrap::getColorSpace, &slideio::ColorTransformationWrap::setColorSpace, "Target color space");
    py::enum_<slideio::ColorSpace>(m, "ColorSpace")
        .value("GRAY", slideio::ColorSpace::GRAY)
        .value("HSV", slideio::ColorSpace::HSV)
        .value("HLS", slideio::ColorSpace::HLS)
        .value("YCbCr", slideio::ColorSpace::YCbCr)
        .value("XYZ", slideio::ColorSpace::XYZ)
        .value("Lab", slideio::ColorSpace::LAB)
        .value("Luv", slideio::ColorSpace::LUV)
        .value("YUV", slideio::ColorSpace::YUV)
        .export_values();
    py::enum_<slideio::ColorTarget>(m, "ColorTarget")
        .value("SRGB", slideio::ColorTarget::sRGB)
        .value("LINEAR_RGB", slideio::ColorTarget::LinearRGB)
        .value("LAB", slideio::ColorTarget::Lab)
        .value("XYZ", slideio::ColorTarget::XYZ);
    py::enum_<slideio::ColorProfileSource>(m, "ColorProfileSource")
        .value("NONE", slideio::ColorProfileSource::None)
        .value("EMBEDDED", slideio::ColorProfileSource::Embedded)
        .value("ASSUMED", slideio::ColorProfileSource::Assumed)
        .value("SUPPLIED", slideio::ColorProfileSource::Supplied);
    py::enum_<slideio::RenderingIntent>(m, "RenderingIntent")
        .value("PERCEPTUAL", slideio::RenderingIntent::Perceptual)
        .value("RELATIVE_COLORIMETRIC", slideio::RenderingIntent::RelativeColorimetric)
        .value("SATURATION", slideio::RenderingIntent::Saturation)
        .value("ABSOLUTE_COLORIMETRIC", slideio::RenderingIntent::AbsoluteColorimetric);
    py::enum_<slideio::IccColorSpace>(m, "IccColorSpace")
        .value("UNKNOWN", slideio::IccColorSpace::Unknown)
        .value("GRAY", slideio::IccColorSpace::Gray)
        .value("RGB", slideio::IccColorSpace::RGB)
        .value("CMYK", slideio::IccColorSpace::CMYK)
        .value("LAB", slideio::IccColorSpace::Lab)
        .value("XYZ", slideio::IccColorSpace::XYZ)
        .value("YCBCR", slideio::IccColorSpace::YCbCr);
    py::enum_<slideio::MissingProfilePolicy>(m, "MissingProfilePolicy")
        .value("ASSUME_SRGB", slideio::MissingProfilePolicy::AssumeSRGB)
        .value("PASS_THROUGH", slideio::MissingProfilePolicy::PassThrough)
        .value("FAIL", slideio::MissingProfilePolicy::Fail);
    py::class_<slideio::ColorProfileInfo>(m, "ColorProfileInfo")
        .def_readonly("present", &slideio::ColorProfileInfo::present)
        .def_readonly("source", &slideio::ColorProfileInfo::source)
        .def_readonly("description", &slideio::ColorProfileInfo::description)
        .def_readonly("manufacturer", &slideio::ColorProfileInfo::manufacturer)
        .def_readonly("model", &slideio::ColorProfileInfo::model)
        .def_readonly("version", &slideio::ColorProfileInfo::version)
        .def_readonly("data_space", &slideio::ColorProfileInfo::dataSpace)
        .def_readonly("connection_space", &slideio::ColorProfileInfo::connectionSpace)
        .def_readonly("intent", &slideio::ColorProfileInfo::intent)
        .def_readonly("white_point", &slideio::ColorProfileInfo::whitePoint)
        .def_readonly("size", &slideio::ColorProfileInfo::dataSize)
        .def("__repr__", &slideio::ColorProfileInfo::toString);
    py::class_<slideio::ColorManagementWrap, slideio::TransformationWrapper>(m, "ColorManagement")
        .def(py::init<>())
        .def_property_readonly("type", &slideio::ColorManagementWrap::getType, "Type of transformation")
        .def_property("target", &slideio::ColorManagementWrap::getTarget,
                      &slideio::ColorManagementWrap::setTarget, "Target colour space")
        .def_property("intent", &slideio::ColorManagementWrap::getIntent,
                      &slideio::ColorManagementWrap::setIntent, "ICC rendering intent")
        .def_property("black_point_compensation",
                      &slideio::ColorManagementWrap::getBlackPointCompensation,
                      &slideio::ColorManagementWrap::setBlackPointCompensation,
                      "Apply black point compensation")
        .def_property("missing_profile_policy",
                      &slideio::ColorManagementWrap::getMissingProfilePolicy,
                      &slideio::ColorManagementWrap::setMissingProfilePolicy,
                      "What to do when the slide embeds no ICC profile")
        .def_property("source_profile_override",
                      [](const slideio::ColorManagementWrap& self) -> py::object {
                          const slideio::ColorProfile& profile = self.getSourceProfileOverride();
                          if (profile.isEmpty()) {
                              // None, not b"", so absence reads as absence -- the same
                              // convention Scene.get_color_profile() uses.
                              return py::none();
                          }
                          return py::bytes(
                              reinterpret_cast<const char*>(profile.getData().data()),
                              profile.getSize());
                      },
                      [](slideio::ColorManagementWrap& self, py::object value) {
                          if (value.is_none()) {
                              self.setSourceProfileOverride(slideio::ColorProfile());
                              return;
                          }
                          if (!py::isinstance<py::bytes>(value)) {
                              throw py::type_error(
                                  "source_profile_override expects raw ICC profile bytes"
                                  " or None");
                          }
                          const std::string raw = value.cast<std::string>();
                          std::vector<uint8_t> data(raw.begin(), raw.end());
                          // ColorProfile stamps non-empty bytes Embedded and nothing
                          // here corrects that, because ColorManagement does it
                          // itself: on bind it restamps a valid override Supplied,
                          // whatever provenance the bytes arrived with. Leaving the
                          // label to the one place that knows the profile did not
                          // come out of the file keeps the two from disagreeing.
                          self.setSourceProfileOverride(slideio::ColorProfile(std::move(data)));
                      },
                      "Raw ICC profile bytes to convert from, overriding whatever the"
                      " scene embeds. For a scanner a lab has characterised itself:"
                      " supplying it makes the conversion colorimetric even for a slide"
                      " that carries no profile, so MissingProfilePolicy.FAIL no longer"
                      " applies. Assign None to clear it.");
    py::enum_<slideio::StainPreset>(m, "StainPreset")
        .value("HE", slideio::StainPreset::HE)
        .value("HDAB", slideio::StainPreset::HDAB)
        .value("HED", slideio::StainPreset::HED)
        .value("CUSTOM", slideio::StainPreset::Custom);
    py::class_<slideio::StainSeparationWrap, slideio::TransformationWrapper>(m, "StainSeparation",
        "Separates brightfield RGB into per-stain amounts (colour deconvolution).\n\n"
        "The method is Ruifrok and Johnston's. For each pixel with channel intensities\n"
        "I = (R, G, B) and background (white-level) intensity I0:\n\n"
        "1. optical density OD_c = -log10(clamp(I_c, 1, I0) / I0), per channel (the\n"
        "   lower clamp of 1 only avoids log(0));\n"
        "2. stain amounts C = OD * M^-1, where M has one unit-length OD vector per row\n"
        "   (the stains, plus, for a two-stain matrix, a third complementary row built\n"
        "   the ImageJ way);\n"
        "3. the stain channels of C are returned as float32, in matrix order and named\n"
        "   after the stains. Units are optical density; values are never clamped, so a\n"
        "   negative amount means the pixel lies off the stain plane.\n\n"
        "The optional residual channel ('Residual', appended last, two-stain matrices\n"
        "only) is the amount along the complementary row.\n\n"
        "Input must be three channels of uint8 or uint16, used as encoded (no sRGB\n"
        "linearisation). background is I0: 0 means auto (255 for 8-bit; 2^bits-1 for\n"
        "16-bit data whose significant bits are known, else 65535), otherwise a value\n"
        ">= 1. Configuration errors raise RuntimeError when transform_scene is called,\n"
        "not on the first tile read.\n\n"
        "Relation to other tools: the matrices match ImageJ's Colour Deconvolution and\n"
        "the OD formula is plain base-10 optical density, but the numbers are not equal\n"
        "to other tools' output, by design. ImageJ rescales OD to an 8-bit 0-255 display\n"
        "range and offsets intensities by one, so its numbers are a monotone rescaling\n"
        "of ours. scikit-image rgb2hed divides OD by 6, works on [0, 1] input, does not\n"
        "normalise rows, uses its own HED matrix, and in recent versions clamps negative\n"
        "amounts to zero.")
        .def(py::init<>())
        .def_property_readonly("type", &slideio::StainSeparationWrap::getType, "Type of transformation")
        .def_property("preset", &slideio::StainSeparationWrap::getPreset,
                      &slideio::StainSeparationWrap::setPreset,
                      "Stain preset (default HE). Custom stains set earlier are kept.")
        .def_property("residual", &slideio::StainSeparationWrap::getResidual,
                      &slideio::StainSeparationWrap::setResidual,
                      "Append a 'Residual' channel (two-stain matrices only; default False)")
        .def_property("background", &slideio::StainSeparationWrap::getBackground,
                      &slideio::StainSeparationWrap::setBackground,
                      "Background intensity I0; 0 (default) means auto, otherwise >= 1")
        .def_property_readonly("stain_names", &slideio::StainSeparationWrap::getStainNames,
                               "Names of the stain output channels")
        .def_property_readonly("stain_vectors", &slideio::StainSeparationWrap::getStainVectors,
                               "Optical-density vector of each stain as configured (before normalisation), one row per stain")
        .def("set_custom_stains", &slideio::StainSeparationWrap::setCustomStains,
             py::arg("names"), py::arg("vectors"),
             "Supply 2 or 3 named optical-density vectors (each a sequence of 3 floats)"
             " and select StainPreset.CUSTOM.");
    py::enum_<slideio::DataType>(m, "DataType")
        .value("Byte", slideio::DataType::DT_Byte)
        .value("Int8", slideio::DataType::DT_Int8)
        .value("Int16", slideio::DataType::DT_Int16)
        .value("Float16", slideio::DataType::DT_Float16)
        .value("Int32", slideio::DataType::DT_Int32)
        .value("Float32", slideio::DataType::DT_Float32)
        .value("Float64", slideio::DataType::DT_Float64)
        .value("UInt16", slideio::DataType::DT_UInt16)
        .value("Unknown", slideio::DataType::DT_Unknown)
        .value("None", slideio::DataType::DT_None)
        .export_values();
    py::class_<slideio::GaussianBlurFilterWrap, slideio::TransformationWrapper>(m, "GaussianBlurFilter")
        .def(py::init<>())
        .def_property_readonly("type", &slideio::GaussianBlurFilterWrap::getType, "Type of transformation")
        .def_property("kernel_size_x", &slideio::GaussianBlurFilterWrap::getKernelSizeX, &slideio::GaussianBlurFilterWrap::setKernelSizeX, "Kernel size along x-axis")
        .def_property("kernel_size_y", &slideio::GaussianBlurFilterWrap::getKernelSizeY, &slideio::GaussianBlurFilterWrap::setKernelSizeY, "Kernel size along y-axis")
        .def_property("sigma_x", &slideio::GaussianBlurFilterWrap::getSigmaX, &slideio::GaussianBlurFilterWrap::setSigmaX, "Sigma along x-axis")
        .def_property("sigma_y", &slideio::GaussianBlurFilterWrap::getSigmaY, &slideio::GaussianBlurFilterWrap::setSigmaY, "Sigma along y-axis");
    py::class_<slideio::MedianBlurFilterWrap, slideio::TransformationWrapper>(m, "MedianBlurFilter")
        .def(py::init<>())
        .def_property_readonly("type", &slideio::MedianBlurFilterWrap::getType, "Type of transformation")
        .def_property("kernel_size", &slideio::MedianBlurFilterWrap::getKernelSize, &slideio::MedianBlurFilterWrap::setKernelSize, "Kernel size");
    py::class_<slideio::SobelFilterWrap, slideio::TransformationWrapper>(m, "SobelFilter")
        .def(py::init<>())
        .def_property_readonly("type", &slideio::SobelFilterWrap::getType, "Type of transformation")
        .def_property("kernel_size", &slideio::SobelFilterWrap::getKernelSize, &slideio::SobelFilterWrap::setKernelSize, "Kernel size")
        .def_property("dx", &slideio::SobelFilterWrap::getDx, &slideio::SobelFilterWrap::setDx, "Derivative order along x-axis")
        .def_property("dy", &slideio::SobelFilterWrap::getDy, &slideio::SobelFilterWrap::setDy, "Derivative order along y-axis")
        .def_property("depth", &slideio::SobelFilterWrap::getDepth, &slideio::SobelFilterWrap::setDepth, "Depth of output image")
        .def_property("scale", &slideio::SobelFilterWrap::getScale, &slideio::SobelFilterWrap::setScale, "Scale factor")
        .def_property("delta", &slideio::SobelFilterWrap::getDelta, &slideio::SobelFilterWrap::setDelta, "Delta value");
    py::class_<slideio::ScharrFilterWrap, slideio::TransformationWrapper>(m, "ScharrFilter")
        .def(py::init<>())
        .def_property_readonly("type", &slideio::ScharrFilterWrap::getType, "Type of transformation")
        .def_property("dx", &slideio::ScharrFilterWrap::getDx, &slideio::ScharrFilterWrap::setDx, "Derivative order along x-axis")
        .def_property("dy", &slideio::ScharrFilterWrap::getDy, &slideio::ScharrFilterWrap::setDy, "Derivative order along y-axis")
        .def_property("depth", &slideio::ScharrFilterWrap::getDepth, &slideio::ScharrFilterWrap::setDepth, "Depth of output image")
        .def_property("scale", &slideio::ScharrFilterWrap::getScale, &slideio::ScharrFilterWrap::setScale, "Scale factor")
        .def_property("delta", &slideio::ScharrFilterWrap::getDelta, &slideio::ScharrFilterWrap::setDelta, "Delta value");
    py::class_<slideio::LaplacianFilterWrap, slideio::TransformationWrapper>(m, "LaplacianFilter")
        .def(py::init<>())
        .def_property_readonly("type", &slideio::LaplacianFilterWrap::getType, "Type of transformation")
        .def_property("kernel_size", &slideio::LaplacianFilterWrap::getKernelSize, &slideio::LaplacianFilterWrap::setKernelSize, "Kernel size")
        .def_property("depth", &slideio::LaplacianFilterWrap::getDepth, &slideio::LaplacianFilterWrap::setDepth, "Depth of output image")
        .def_property("scale", &slideio::LaplacianFilterWrap::getScale, &slideio::LaplacianFilterWrap::setScale, "Scale factor")
        .def_property("delta", &slideio::LaplacianFilterWrap::getDelta, &slideio::LaplacianFilterWrap::setDelta, "Delta value");
    py::class_<slideio::BilateralFilterWrap, slideio::TransformationWrapper>(m, "BilateralFilter")
        .def(py::init<>())
        .def_property_readonly("type", &slideio::BilateralFilterWrap::getType, "Type of transformation")
        .def_property("diameter", &slideio::BilateralFilterWrap::getDiameter, &slideio::BilateralFilterWrap::setDiameter, "Diameter of each pixel neighborhood")
        .def_property("sigma_color", &slideio::BilateralFilterWrap::getSigmaColor, &slideio::BilateralFilterWrap::setSigmaColor, "Filter sigma in the color space")
        .def_property("sigma_space", &slideio::BilateralFilterWrap::getSigmaSpace, &slideio::BilateralFilterWrap::setSigmaSpace, "Filter sigma in the coordinate space");
    py::class_<slideio::CannyFilterWrap, slideio::TransformationWrapper>(m, "CannyFilter")
        .def(py::init<>())
        .def_property_readonly("type", &slideio::CannyFilterWrap::getType, "Type of transformation")
        .def_property("threshold1", &slideio::CannyFilterWrap::getThreshold1, &slideio::CannyFilterWrap::setThreshold1, "First threshold for the hysteresis procedure")
        .def_property("threshold2", &slideio::CannyFilterWrap::getThreshold2, &slideio::CannyFilterWrap::setThreshold2, "Second threshold for the hysteresis procedure")
        .def_property("aperture_size", &slideio::CannyFilterWrap::getApertureSize, &slideio::CannyFilterWrap::setApertureSize, "Aperture size for the Sobel operator")
        .def_property("l2gradient", &slideio::CannyFilterWrap::getL2Gradient, &slideio::CannyFilterWrap::setL2Gradient, "Indicates, whether L2 norm should be used");
    py::class_<slideio::LevelInfo>(m, "LevelInfo")
        .def_property_readonly("size", &slideio::LevelInfo::getSize, "Size of the level")
        .def_property_readonly("tile_size", &slideio::LevelInfo::getTileSize, "Size of the tile")
        .def_property_readonly("level", &slideio::LevelInfo::getLevel, "Level index")
        .def_property_readonly("scale", &slideio::LevelInfo::getScale, "Scale coefficient")
        .def_property_readonly("magnification", &slideio::LevelInfo::getMagnification, "Level magnification")
        .def_property_readonly("tile_count", &slideio::LevelInfo::getTileCount, "Number of tiles of the level")
        .def("get_tile_rect", &slideio::LevelInfo::getTileRect, py::arg("index"),
             "Returns the rectangle of a tile in level coordinates. Edge tiles overhang the level.")
        .def("__repr__", &slideio::LevelInfo::toString);
    py::class_<slideio::Size>(m, "Size")
        .def(py::init<int, int>())
        .def_readwrite("width", &slideio::Size::width)
        .def_readwrite("height", &slideio::Size::height);
}