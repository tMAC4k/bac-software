// SPDX-License-Identifier: MIT
//
// Derived from Antmicro Renode's STMCAN peripheral (MIT licensed).
// Copyright (c) 2010-2025 Antmicro
// Copyright (c) 2011-2015 Realtime Embedded
//
// BAC CubeSat compatibility wrapper for Renode's STM32 bxCAN model.
//
// STM32 bxCAN comes out of reset with MCR.SLEEP set. Zephyr enters
// initialization by setting MCR.INRQ before it clears MCR.SLEEP. Real bxCAN
// acknowledges this transition, but Renode 1.16.1 only sets MSR.INAK when
// INRQ is set and SLEEP is already clear. Normalize that write before passing
// it to the upstream model.
//
// The upstream model also generates RDTR before filter evaluation assigns the
// filter match index. Zephyr uses that index to select the registered receive
// callback, so regenerate RDTR after matching. The rest of STMCAN (registers,
// filters, FIFOs and IRQs) remains unchanged.
//
// STMCAN's interface methods are not virtual, so this subclass must hide them
// and explicitly reimplement IDoubleWordPeripheral and ICAN. Keep both CAN
// instances typed as BacStmCan; calls through a concrete STMCAN reference would
// bypass these compatibility methods.

using System;
using System.Reflection;

using Antmicro.Renode.Core.CAN;
using Antmicro.Renode.Peripherals.Bus;

namespace Antmicro.Renode.Peripherals.CAN
{
    public class BacStmCan : STMCAN, IDoubleWordPeripheral, ICAN
    {
        public BacStmCan(STMCAN master = null) : base(master)
        {
        }

        public new void WriteDoubleWord(long offset, uint value)
        {
            if(offset == MasterControlRegisterOffset && (value & InitializationRequest) != 0)
            {
                value &= ~SleepRequest;
            }

            base.WriteDoubleWord(offset, value);

            if(offset == MasterControlRegisterOffset)
            {
                sleepRequest = (value & SleepRequest) != 0;
                autoWakeUp = (value & AutoWakeUpMode) != 0;
            }
            else if(offset == BitTimingRegisterOffset)
            {
                loopbackMode = (value & LoopbackMode) != 0;
            }
        }

        public new void OnFrameReceived(CANMessageFrame message)
        {
            // Preserve STMCAN's wakeup/SCE handling and its loopback guard.
            // Only the normal receive path needs the corrected FMI ordering.
            if(sleepRequest || loopbackMode)
            {
                base.OnFrameReceived(message);
                if(sleepRequest && autoWakeUp)
                {
                    sleepRequest = false;
                }
                return;
            }

            for(var fifo = 0; fifo < FifoFiltersPrioritized.Length; fifo++)
            {
                var candidate = new CANMessage(message);
                if(!FilterCANMessage(fifo, candidate))
                {
                    continue;
                }

                // The upstream constructor generates RDTR before filter
                // matching assigns FilterMatchIndex. Regenerate it so Zephyr
                // dispatches the frame to the callback belonging to this
                // hardware filter rather than callback zero.
                candidate.GenerateRDTRRegister();
                ReceiveCANMessage(candidate);
            }

            RaiseFrameReceived(message);
        }

        uint IDoubleWordPeripheral.ReadDoubleWord(long offset)
        {
            return base.ReadDoubleWord(offset);
        }

        void IDoubleWordPeripheral.WriteDoubleWord(long offset, uint value)
        {
            WriteDoubleWord(offset, value);
        }

        event Action<CANMessageFrame> ICAN.FrameSent
        {
            add { FrameSent += value; }
            remove { FrameSent -= value; }
        }

        void ICAN.OnFrameReceived(CANMessageFrame message)
        {
            OnFrameReceived(message);
        }

        private void RaiseFrameReceived(CANMessageFrame message)
        {
            // C# only allows an event to be raised by its declaring type.
            // Preserve STMCAN's public diagnostic event while replacing its
            // non-virtual receive method by invoking the backing delegate.
            var callback = frameReceivedField.GetValue(this) as Action<int, byte[]>;
            callback?.Invoke((int)CANMessage.GetRIRFromCANMessageFrame(message), message.Data);
        }

        private const long MasterControlRegisterOffset = 0x0;
        private const long BitTimingRegisterOffset = 0x1C;
        private const uint InitializationRequest = 1u << 0;
        private const uint SleepRequest = 1u << 1;
        private const uint AutoWakeUpMode = 1u << 5;
        private const uint LoopbackMode = 1u << 30;

        private static readonly FieldInfo frameReceivedField = typeof(STMCAN).GetField(
            "FrameReceived", BindingFlags.Instance | BindingFlags.NonPublic);

        private bool sleepRequest = true;
        private bool autoWakeUp;
        private bool loopbackMode;
    }
}
