#ifndef IT2SPC_H
#define IT2SPC_H

#include "itloader.h"
#include "optimization.h"

namespace IT2SPC {

	//---------------------------------------------
	class Source {
	//---------------------------------------------
	private:
		u16		Length;
		u16		Loop;
		u8		*Data;

		double	TuningFactor;

	public:
		Source(
			const ITLoader::SampleData & );
		~Source();

		std::string id;

		bool	Compare( const Source& ) const;
		void	Export( IO::File &, bool ) const;

		int		GetDataLength() const {
			return Length;
		}

		int GetLoopPoint() const {
			return Loop;
		}

		double GetTuningFactor() const {
			return TuningFactor;
		}
	};

	//---------------------------------------------
	class Sample {
	//---------------------------------------------
	private:
		u8		DefaultVolume;
		u8		GlobalVolume;
		u16		PitchBase;
		u8		DirectoryIndex;
		u8		SetPan;
		u16 C5Base;
		u8 RightDirectory;

	public:
		struct Offset { u8 offset, directory; s16 adjustment; };
		std::vector<Offset> Offsets;
		Sample( const ITLoader::Sample &, int, double, int );

		void Export( IO::File & ) const;
	};

	typedef struct{
		u8	y;
		u16	duration;
		s16 delta;
        u16 remainder;
        u8 direction;
	} EnvelopeNode;

	//---------------------------------------------
	class Instrument {
	//---------------------------------------------
	private:
		u16		Fadeout;
		u8		SampleIndex;
		u8		GlobalVolume;
		u8		SetPan;
		u8		EnvelopeLength;
		u8		EnvelopeSustain;
		u8		EnvelopeLoopStart;
		u8		EnvelopeLoopEnd;
		EnvelopeNode *EnvelopeData;
		std::vector<u8> Keymap;

	public:
		Instrument( const ITLoader::Instrument & );
		~Instrument();

		int GetExportSize() const {
			return 8 + (EnvelopeLength ? (3 + EnvelopeLength) : 0) + Keymap.size();
		}

		void Export( IO::File & ) const;
	};

	//---------------------------------------------
	class Pattern {
	//---------------------------------------------
	private:
		u8		Rows;

		std::vector<u8> Data;
		std::vector<u8> Packed;
		struct Reference { unsigned at, pattern, offset; };
		std::vector<Reference> References;
	public:
		Pattern( ITLoader::Pattern & );
		~Pattern();

		int GetExportSize() {
			return 1 + Packed.size();
		}

		static void PackShared(std::vector<Pattern *> &patterns);
		void Export( IO::File &file, const std::vector<u16> &addresses ) const;
	};

	//---------------------------------------------
	class Module {
	//---------------------------------------------
		u8	InitialVolume;
		u8	InitialTempo;
		u8	InitialSpeed;
		u8 MixingVolume;
	u8 FormatVersion;
		u8 MutedMask;
		u8 FreeVoiceMask;
		u8 CompanionMask;
		u8 Companions[8];
		u8	InitialChannelVolume[8];
		u8	InitialChannelPanning[8];

		u8	EchoVolumeL;
		u8	EchoVolumeR;
		u8	EchoDelay;
		u8	EchoFeedback;
		u8	EchoFIR[8];
		u8	EchoEnable;

		u8	Sequence[200];

		// <pointers>
		std::vector<Pattern*> Patterns;
		std::vector<Instrument*> Instruments;
		std::vector<Sample*> Samples;


		void ParseSMOption( const char * );
		void ParseSMOptions( const ITLoader::Module & );

	public:
		Module(
			const ITLoader::Module &,
			const std::vector<u16> &,
			const std::vector<u8> &,
			const std::vector<Source*> &, const std::vector<std::vector<Sample::Offset> > &, const std::vector<u8> &, const ForkUsage & );

		~Module();

		std::string id;
		std::vector<u16> SourceList;
		u32 totalsize;

		int GetExportSize_Header() const {
			return 630;
		}

		void Export( IO::File &file, bool ) const;
	};

	//---------------------------------------------
	class Bank {
	//---------------------------------------------
		std::vector<Module*> Modules;
		std::vector<Source*> Sources;

	public:
		Bank( const ITLoader::Bank &, bool, bool );
		~Bank();

		void AddModule( const ITLoader::Module & );
		int AddSource( Source * );
		void AddSource( const ITLoader::SampleData & );

		bool HiROM;

		void Export( const char * ) const;
		void ExportASM( const char *, const char * ) const;
		void ExportINC( const char * ) const;

		void MakeSPC( const char * ) const;
	};
}

#endif // IT2SPC_H
