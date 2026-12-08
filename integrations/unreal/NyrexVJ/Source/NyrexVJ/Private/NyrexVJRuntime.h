#pragma once

#include "CoreMinimal.h"
#include "Common/UdpSocketReceiver.h"
#include "HAL/CriticalSection.h"
#include "Interfaces/IPv4/IPv4Endpoint.h"
#include "Core/NyrexSession.h"

class FNyrexVJRuntime
{
public:
	static constexpr int32 MaxPendingEvents = static_cast<int32>(NyrexCore::kMaxPendingEvents);

	void OnReceived(const FArrayReaderPtr& Data, const FIPv4Endpoint& Sender);

	NyrexCore::SessionUpdate Collect();

	void SetListening(bool bListening);

	bool IsConnected() const;

	bool TryBeginPing(double IntervalSeconds, int32& OutId);

	void CancelPing(int32 Id);

	bool HostAnswersPing() const;

	float ReadSpectrumBand(int32 Index) const;

	NyrexCore::LinkStats ReadLinkStats() const;

	NyrexCore::LatencyStats ReadLatencyStats() const;

	void ResetLatency();

	TArray<float> ReadSpectrum() const;

	bool ReadParameter(const std::string& Name, float& OutValue) const;

	TArray<FString> ReadParameterNames() const;

	FString ReadVersion() const;

	template <typename T>
	T Read(T NyrexCore::NyrexState::*Member) const
	{
		FScopeLock Lock(&Mutex);
		return Session.read(Member);
	}

private:
	mutable FCriticalSection Mutex;
	NyrexCore::Session Session;
};
