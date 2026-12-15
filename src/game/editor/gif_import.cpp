// TClient: animated GIF import
// Importing a .gif through the image dialog adds one image containing all
// frames side by side, one color envelope that toggles the visibility of a
// quad per frame (the classic way animated quads are built in DDNet maps)
// and a quad layer that plays the animation.

#include <base/io.h>
#include <base/math.h>
#include <base/str.h>
#include <base/types.h>

#include <engine/gfx/image_manipulation.h>
#include <engine/storage.h>

#include <game/editor/editor.h>
#include <game/editor/mapitems/envelope.h>
#include <game/editor/mapitems/image.h>
#include <game/editor/mapitems/layer_quads.h>
#include <game/editor/mapitems/map.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

namespace {

constexpr int MAX_GIF_FRAMES = 256;
constexpr int MAX_GIF_SCREEN_DIMENSION = 4096;
constexpr int64_t MAX_GIF_ATLAS_WIDTH = 8192;

struct SGifFrame
{
	std::vector<uint8_t> m_vRgba; // full logical screen, RGBA
	int m_DelayMs = 100;
};

class CGifDecoder
{
public:
	CGifDecoder(const uint8_t *pData, size_t Size) :
		m_pData(pData), m_Size(Size) {}

	bool Decode(std::vector<SGifFrame> &vFrames, int &ScreenWidth, int &ScreenHeight, char *pError, size_t ErrorSize)
	{
		if(m_Size < 13 || (memcmp(m_pData, "GIF87a", 6) != 0 && memcmp(m_pData, "GIF89a", 6) != 0))
			return Fail(pError, ErrorSize, "not a GIF file");
		m_Pos = 6; // signature

		ScreenWidth = ReadU16();
		ScreenHeight = ReadU16();
		const uint8_t Packed = ReadByte();
		ReadByte(); // background color index
		ReadByte(); // aspect ratio
		if(ScreenWidth <= 0 || ScreenHeight <= 0 || ScreenWidth > MAX_GIF_SCREEN_DIMENSION || ScreenHeight > MAX_GIF_SCREEN_DIMENSION)
			return Fail(pError, ErrorSize, "GIF has an unsupported size");

		const size_t NumPixels = (size_t)ScreenWidth * ScreenHeight;
		std::vector<uint8_t> GlobalPalette;
		if(Packed & 0x80)
			ReadPalette(GlobalPalette, 2 << (Packed & 0x07));

		std::vector<uint8_t> Canvas(NumPixels * 4, 0);
		std::vector<uint8_t> SavedCanvas;
		bool HasFrame = false;

		while(m_Pos < m_Size)
		{
			const uint8_t BlockType = ReadByte();
			if(BlockType == 0x3B) // trailer
				break;

			if(BlockType == 0x21) // extension
			{
				const uint8_t Label = ReadByte();
				if(Label == 0xF9) // graphic control
					ParseGraphicControl();
				else
					SkipSubBlocks();
				continue;
			}

			if(BlockType != 0x2C) // image descriptor
			{
				SkipSubBlocks();
				continue;
			}

			const int Left = ReadU16();
			const int Top = ReadU16();
			const int Width = ReadU16();
			const int Height = ReadU16();
			const uint8_t ImgPacked = ReadByte();
			std::vector<uint8_t> LocalPalette;
			const std::vector<uint8_t> *pPalette = &GlobalPalette;
			if(ImgPacked & 0x80)
			{
				ReadPalette(LocalPalette, 2 << (ImgPacked & 0x07));
				pPalette = &LocalPalette;
			}
			if(pPalette->empty())
				return Fail(pError, ErrorSize, "GIF has no color table");

			std::vector<uint8_t> vIndices;
			m_Interlaced = (ImgPacked & 0x40) != 0;
			if(!ReadImageData(Width, Height, vIndices))
				return Fail(pError, ErrorSize, "corrupt GIF image data");

			// apply disposal of the previous frame
			if(HasFrame)
			{
				if(m_DisposalMethod == 2)
				{
					for(int y = m_LastTop; y < m_LastTop + m_LastHeight; y++)
					{
						if(y < 0 || y >= ScreenHeight)
							continue;
						for(int x = std::max(m_LastLeft, 0); x < std::min(m_LastLeft + m_LastWidth, ScreenWidth); x++)
							std::fill_n(&Canvas[((size_t)y * ScreenWidth + x) * 4], 4, 0);
					}
				}
				else if(m_DisposalMethod == 3 && SavedCanvas.size() == Canvas.size())
				{
					std::copy(SavedCanvas.begin(), SavedCanvas.end(), Canvas.begin());
				}
			}
			if(m_DisposalMethod == 3)
				SavedCanvas = Canvas;

			// draw current frame onto the canvas
			for(int Row = 0; Row < Height; Row++)
			{
				const int CanvasY = Top + Row;
				if(CanvasY < 0 || CanvasY >= ScreenHeight)
					continue;
				for(int Col = 0; Col < Width; Col++)
				{
					const int CanvasX = Left + Col;
					if(CanvasX < 0 || CanvasX >= ScreenWidth)
						continue;
					const uint8_t Index = vIndices[(size_t)Row * Width + Col];
					if(Index == m_TransparentIndex)
						continue;
					const size_t PaletteIdx = (size_t)Index * 3;
					if(PaletteIdx + 2 >= pPalette->size())
						continue;
					uint8_t *pDest = &Canvas[((size_t)CanvasY * ScreenWidth + CanvasX) * 4];
					pDest[0] = (*pPalette)[PaletteIdx + 0];
					pDest[1] = (*pPalette)[PaletteIdx + 1];
					pDest[2] = (*pPalette)[PaletteIdx + 2];
					pDest[3] = 255;
				}
			}

			SGifFrame Frame;
			Frame.m_vRgba = Canvas;
			Frame.m_DelayMs = m_DelayCs > 0 ? m_DelayCs * 10 : 100;
			if(Frame.m_DelayMs < 20)
				Frame.m_DelayMs = 100; // browsers treat delays below 20ms as 100ms
			vFrames.push_back(std::move(Frame));
			HasFrame = true;
			m_LastLeft = Left;
			m_LastTop = Top;
			m_LastWidth = Width;
			m_LastHeight = Height;

			m_TransparentIndex = -1;
			m_DisposalMethod = 0;
			m_DelayCs = 0;
		}

		if(vFrames.empty())
			return Fail(pError, ErrorSize, "GIF contains no frames");
		if(vFrames.size() > MAX_GIF_FRAMES)
			vFrames.resize(MAX_GIF_FRAMES);
		return true;
	}

private:
	const uint8_t *m_pData;
	size_t m_Size;
	size_t m_Pos = 0;

	int m_DelayCs = 0;
	int m_TransparentIndex = -1;
	int m_DisposalMethod = 0;
	bool m_Interlaced = false;
	int m_LastLeft = 0, m_LastTop = 0, m_LastWidth = 0, m_LastHeight = 0;

	static bool Fail(char *pError, size_t ErrorSize, const char *pMessage)
	{
		if(pError != nullptr && ErrorSize > 0)
			str_copy(pError, pMessage, ErrorSize);
		return false;
	}

	uint8_t ReadByte()
	{
		if(m_Pos >= m_Size)
			return 0;
		return m_pData[m_Pos++];
	}

	int ReadU16()
	{
		const int Lo = ReadByte();
		const int Hi = ReadByte();
		return Lo | (Hi << 8);
	}

	void ReadPalette(std::vector<uint8_t> &vPalette, int NumColors)
	{
		vPalette.resize((size_t)NumColors * 3);
		for(size_t i = 0; i < vPalette.size(); i++)
			vPalette[i] = ReadByte();
	}

	void ParseGraphicControl()
	{
		const int Size = ReadByte();
		int Left = Size;
		if(Left >= 4)
		{
			const uint8_t Packed = ReadByte();
			m_DelayCs = ReadU16();
			const uint8_t TransparentIndex = ReadByte(); // present regardless of the transparency flag
			m_TransparentIndex = (Packed & 0x01) ? TransparentIndex : -1;
			m_DisposalMethod = (Packed >> 2) & 0x07;
			Left -= 4;
		}
		while(Left-- > 0)
			ReadByte();
		ReadByte(); // block terminator
	}

	void SkipSubBlocks()
	{
		int Size = ReadByte();
		while(Size > 0)
		{
			m_Pos += Size;
			if(m_Pos > m_Size)
				m_Pos = m_Size;
			Size = ReadByte();
		}
	}

	bool ReadImageData(int Width, int Height, std::vector<uint8_t> &vIndices)
	{
		if(Width <= 0 || Height <= 0)
			return false;
		const int MinCodeSize = ReadByte();
		if(MinCodeSize < 2 || MinCodeSize > 11)
			return false;

		std::vector<uint8_t> vData;
		int Size = ReadByte();
		while(Size > 0)
		{
			for(int i = 0; i < Size; i++)
				vData.push_back(ReadByte());
			Size = ReadByte();
		}

		// LZW decode
		const int ClearCode = 1 << MinCodeSize;
		const int EndCode = ClearCode + 1;
		int CodeSize = MinCodeSize + 1;
		int NextCode = EndCode + 1;
		std::vector<std::pair<int, int>> vDictionary(4096, {0, -1});
		for(int i = 0; i < ClearCode; i++)
			vDictionary[i] = {i, -1};

		vIndices.reserve((size_t)Width * Height);
		size_t BitPos = 0;
		int PrevCode = -1;
		const auto ReadCode = [&]() -> int {
			int Code = 0;
			for(int i = 0; i < CodeSize; i++)
			{
				const size_t BytePos = BitPos >> 3;
				if(BytePos >= vData.size())
					return -1;
				const int Bit = (vData[BytePos] >> (BitPos & 7)) & 1;
				Code |= Bit << i;
				BitPos++;
			}
			return Code;
		};

		std::vector<uint8_t> vStack;
		while(true)
		{
			const int Code = ReadCode();
			if(Code == -1)
				break;
			if(Code == EndCode)
				break;
			if(Code == ClearCode)
			{
				CodeSize = MinCodeSize + 1;
				NextCode = EndCode + 1;
				PrevCode = -1;
				continue;
			}
			if(Code < NextCode)
			{
				vStack.clear();
				int Cur = Code;
				while(Cur >= 0)
				{
					vStack.push_back(vDictionary[Cur].first);
					Cur = vDictionary[Cur].second;
				}
			}
			else
			{
				if(PrevCode == -1)
					return false;
				vStack.clear();
				int Cur = PrevCode;
				while(Cur >= 0)
				{
					vStack.push_back(vDictionary[Cur].first);
					Cur = vDictionary[Cur].second;
				}
				vStack.push_back(vStack.back()); // first pixel of previous string
			}
			for(auto it = vStack.rbegin(); it != vStack.rend(); ++it)
				vIndices.push_back(*it);
			if(PrevCode != -1 && NextCode < 4096)
			{
				vDictionary[NextCode++] = {vStack.back(), PrevCode};
				if(NextCode == (1 << CodeSize) && CodeSize < 12)
					CodeSize++;
			}
			PrevCode = Code;
		}

		vIndices.resize((size_t)Width * Height);

		if(m_Interlaced)
			Deinterlace(vIndices, Width, Height);
		return true;
	}

	static void Deinterlace(std::vector<uint8_t> &vIndices, int Width, int Height)
	{
		std::vector<uint8_t> vResult(vIndices.size());
		size_t SourceRow = 0;
		const int aPassStart[4] = {0, 4, 2, 1};
		const int aPassStep[4] = {8, 8, 4, 2};
		for(int Pass = 0; Pass < 4; Pass++)
		{
			for(int y = aPassStart[Pass]; y < Height; y += aPassStep[Pass])
			{
				std::copy_n(&vIndices[SourceRow * Width], Width, &vResult[(size_t)y * Width]);
				SourceRow++;
			}
		}
		vIndices.swap(vResult);
	}
};

} // namespace

bool CEditor::ImportGifImage(const char *pFilename, int StorageType)
{
	IOHANDLE File = Storage()->OpenFile(pFilename, IOFLAG_READ, StorageType);
	if(File == nullptr)
	{
		ShowFileDialogError("Failed to open file '%s'.", pFilename);
		return false;
	}
	const int Length = io_length(File);
	if(Length <= 0)
	{
		io_close(File);
		ShowFileDialogError("Failed to read file '%s'.", pFilename);
		return false;
	}
	std::vector<uint8_t> vData((size_t)Length);
	if(io_read(File, vData.data(), Length) != (unsigned)Length)
	{
		io_close(File);
		ShowFileDialogError("Failed to read file '%s'.", pFilename);
		return false;
	}
	io_close(File);

	std::vector<SGifFrame> vFrames;
	int ScreenWidth = 0, ScreenHeight = 0;
	char aError[128] = {};
	CGifDecoder Decoder(vData.data(), vData.size());
	if(!Decoder.Decode(vFrames, ScreenWidth, ScreenHeight, aError, sizeof(aError)))
	{
		ShowFileDialogError("Failed to load GIF '%s': %s.", pFilename, aError);
		return false;
	}

	// limit the atlas width by dropping frames at the end
	int NumFrames = (int)vFrames.size();
	if((int64_t)ScreenWidth * NumFrames > MAX_GIF_ATLAS_WIDTH)
		NumFrames = std::max(1, (int)(MAX_GIF_ATLAS_WIDTH / ScreenWidth));
	if(NumFrames < (int)vFrames.size())
		vFrames.resize(NumFrames);

	char aName[IO_MAX_PATH_LENGTH];
	fs_split_file_extension(fs_filename(pFilename), aName, sizeof(aName));
	for(const auto &pImage : Map()->m_vpImages)
	{
		if(!str_comp(pImage->m_aName, aName))
		{
			ShowFileDialogError("Image named '%s' was already added.", pImage->m_aName);
			return false;
		}
	}
	if(Map()->m_vpImages.size() >= MAX_MAPIMAGES)
	{
		ShowFileDialogError("Maximum number of images reached.");
		return false;
	}

	// build the frame atlas: all frames side by side
	const size_t AtlasWidth = (size_t)ScreenWidth * NumFrames;
	const size_t AtlasHeight = (size_t)ScreenHeight;

	CImageInfo Info;
	Info.m_Width = AtlasWidth;
	Info.m_Height = AtlasHeight;
	Info.m_Format = CImageInfo::FORMAT_RGBA;
	Info.Allocate();
	for(int i = 0; i < NumFrames; i++)
	{
		for(size_t y = 0; y < AtlasHeight; y++)
		{
			std::copy_n(&vFrames[i].m_vRgba[y * ScreenWidth * 4],
				(size_t)ScreenWidth * 4,
				&Info.m_pData[(y * AtlasWidth + (size_t)i * ScreenWidth) * 4]);
		}
	}

	std::shared_ptr<CEditorImage> pImg = std::make_shared<CEditorImage>(Map());
	*pImg = std::move(Info);

	int TextureLoadFlag = Graphics()->TextureLoadFlags();
	if(AtlasWidth % 16 != 0 || AtlasHeight % 16 != 0)
		TextureLoadFlag = 0;
	pImg->m_External = 0;
	DilateImage(*pImg);
	pImg->m_Texture = Graphics()->LoadTextureRaw(*pImg, TextureLoadFlag, pFilename);
	str_copy(pImg->m_aName, aName);
	pImg->m_Automapper.Load(pImg->m_aName);
	Map()->m_vpImages.push_back(pImg);
	Map()->SortImages();
	Map()->SelectImage(pImg);
	int ImageIndex = -1;
	for(size_t i = 0; i < Map()->m_vpImages.size(); i++)
	{
		if(Map()->m_vpImages[i] == pImg)
			ImageIndex = (int)i;
	}
	if(ImageIndex < 0)
		return false;

	if(NumFrames <= 1)
	{
		// single frame GIFs stay a plain image
		Map()->OnModify();
		OnDialogClose();
		return true;
	}

	// color envelope: each frame's quad is visible only during its slot,
	// the game loops the envelope over its full duration automatically
	std::shared_ptr<CEnvelope> pEnvelope = std::make_shared<CEnvelope>(CEnvelope::EType::COLOR);
	char aEnvName[sizeof(pEnvelope->m_aName)];
	str_format(aEnvName, sizeof(aEnvName), "anim_%s", aName);
	str_copy(pEnvelope->m_aName, aEnvName);

	int StartMs = 0;
	for(int i = 0; i < NumFrames; i++)
	{
		const int EndMs = StartMs + vFrames[i].m_DelayMs;
		pEnvelope->AddPoint(CFixedTime(StartMs), {f2fx(1.0f), f2fx(1.0f), f2fx(1.0f), f2fx(1.0f)});
		pEnvelope->AddPoint(CFixedTime(EndMs), {f2fx(1.0f), f2fx(1.0f), f2fx(1.0f), f2fx(0.0f)});
		StartMs = EndMs;
	}
	for(CEnvPoint_runtime &Point : pEnvelope->m_vPoints)
		Point.m_Curvetype = CURVETYPE_STEP;

	Map()->InsertEnvelope((int)Map()->m_vpEnvelopes.size(), pEnvelope);
	const int EnvelopeIndex = (int)Map()->m_vpEnvelopes.size() - 1;

	// quad layer with one quad per frame, all at the same position
	std::shared_ptr<CLayerGroup> pGroup = Map()->NewGroup();
	str_copy(pGroup->m_aName, aEnvName);
	std::shared_ptr<CLayerQuads> pLayer = std::make_shared<CLayerQuads>(Map());
	str_copy(pLayer->m_aName, aName);
	pGroup->AddLayer(pLayer);
	pLayer->m_Image = ImageIndex;

	StartMs = 0;
	for(int i = 0; i < NumFrames; i++)
	{
		CQuad *pQuad = pLayer->NewQuad(ScreenWidth / 2, ScreenHeight / 2, ScreenWidth, ScreenHeight);
		pQuad->m_ColorEnv = EnvelopeIndex;
		pQuad->m_ColorEnvOffset = StartMs;
		const float U0 = i / (float)NumFrames;
		const float U1 = (i + 1) / (float)NumFrames;
		pQuad->m_aTexcoords[0].x = f2fx(U0);
		pQuad->m_aTexcoords[0].y = f2fx(0.0f);
		pQuad->m_aTexcoords[1].x = f2fx(U1);
		pQuad->m_aTexcoords[1].y = f2fx(0.0f);
		pQuad->m_aTexcoords[2].x = f2fx(U0);
		pQuad->m_aTexcoords[2].y = f2fx(1.0f);
		pQuad->m_aTexcoords[3].x = f2fx(U1);
		pQuad->m_aTexcoords[3].y = f2fx(1.0f);
		StartMs += vFrames[i].m_DelayMs;
	}

	Map()->SelectLayer(0, (int)Map()->m_vpGroups.size() - 1);
	Map()->OnModify();
	OnDialogClose();
	return true;
}
