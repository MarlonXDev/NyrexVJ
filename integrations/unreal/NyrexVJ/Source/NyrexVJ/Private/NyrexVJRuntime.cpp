#include "NyrexVJRuntime.h"

#include "HAL/PlatformTime.h"
#include "Serialization/ArrayReader.h"

void FNyrexVJRuntime::OnReceived(const FArrayReaderPtr& Data, const FIPv4Endpoint& Sender)
{
	if (!Data.IsValid() || Data->Num() <= 0)
	{
		return;
	}

	FScopeLock Lock(&Mutex);
	Session.onPacket(Data->GetData(), static_cast<std::size_t>(Data->Num()), FPlatformTime::Seconds());
}

NyrexCore::SessionUpdate FNyrexVJRuntime::Collect()
{
	FScopeLock Lock(&Mutex);
	return Session.update(FPlatformTime::Seconds());
}

void FNyrexVJRuntime::SetListening(bool bListening)
{
	FScopeLock Lock(&Mutex);
	Session.setListening(bListening, FPlatformTime::Seconds());
}

bool FNyrexVJRuntime::TryBeginPing(double IntervalSeconds, int32& OutId)
{
	FScopeLock Lock(&Mutex);
	std::int32_t Id = 0;
	const bool bBegun = Session.tryBeginPing(FPlatformTime::Seconds(), IntervalSeconds, Id);
	OutId = static_cast<int32>(Id);
	return bBegun;
}

void FNyrexVJRuntime::CancelPing(int32 Id)
{
	FScopeLock Lock(&Mutex);
	Session.cancelPing(static_cast<std::int32_t>(Id));
}

bool FNyrexVJRuntime::HostAnswersPing() const
{
	FScopeLock Lock(&Mutex);
	return Session.hostAnswersPing();
}

float FNyrexVJRuntime::ReadSpectrumBand(int32 Index) const
{
	if (Index < 0 || Index >= NyrexCore::kSpectrumBands)
	{
		return 0.0f;
	}
	FScopeLock Lock(&Mutex);
	return Session.spectrum()[static_cast<std::size_t>(Index)];
}

NyrexCore::LinkStats FNyrexVJRuntime::ReadLinkStats() const
{
	FScopeLock Lock(&Mutex);
	return Session.linkStats(FPlatformTime::Seconds());
}

NyrexCore::LatencyStats FNyrexVJRuntime::ReadLatencyStats() const
{
	FScopeLock Lock(&Mutex);
	return Session.latencyStats();
}

void FNyrexVJRuntime::ResetLatency()
{
	FScopeLock Lock(&Mutex);
	Session.resetLatency();
}

bool FNyrexVJRuntime::IsConnected() const
{
	FScopeLock Lock(&Mutex);
	return Session.connected();
}

TArray<float> FNyrexVJRuntime::ReadSpectrum() const
{
	TArray<float> Result;
	Result.Init(0.0f, NyrexCore::kSpectrumBands);
	FScopeLock Lock(&Mutex);
	const std::array<float, NyrexCore::kSpectrumBands> Bands = Session.spectrum();
	for (int32 Index = 0; Index < NyrexCore::kSpectrumBands; ++Index)
	{
		Result[Index] = Bands[static_cast<std::size_t>(Index)];
	}
	return Result;
}

bool FNyrexVJRuntime::ReadParameter(const std::string& Name, float& OutValue) const
{
	FScopeLock Lock(&Mutex);
	return Session.parameter(Name, OutValue);
}

TArray<FString> FNyrexVJRuntime::ReadParameterNames() const
{
	TArray<FString> Names;
	{
		FScopeLock Lock(&Mutex);
		for (const std::string& Name : Session.parameterNames())
		{
			Names.Add(FString(UTF8_TO_TCHAR(Name.c_str())));
		}
	}
	Names.Sort();
	return Names;
}

FString FNyrexVJRuntime::ReadVersion() const
{
	FScopeLock Lock(&Mutex);
	return FString(UTF8_TO_TCHAR(Session.version().c_str()));
}
