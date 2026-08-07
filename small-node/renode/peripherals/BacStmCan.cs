// SPDX-License-Identifier: MIT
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

using System;

using Antmicro.Renode.Core.CAN;
using Antmicro.Renode.Peripherals.Bus;

namespace Antmicro.Renode.Peripherals.CAN
{
    public class BacStmCan : STMCAN, IDoubleWordPeripheral, ICAN
    {
        public BacStmCan(BacStmCan master = null) : base(master)
        {
        }

        public new uint ReadDoubleWord(long offset)
        {
            return base.ReadDoubleWord(offset);
        }

        public new void WriteDoubleWord(long offset, uint value)
        {
            if(offset == MasterControlRegisterOffset && (value & InitializationRequest) != 0)
            {
                value &= ~SleepRequest;
            }

            base.WriteDoubleWord(offset, value);
        }

        public new void OnFrameReceived(CANMessageFrame message)
        {
            for(var fifo = 0; fifo < NumberOfReceiveFifos; fifo++)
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
        }

        uint IDoubleWordPeripheral.ReadDoubleWord(long offset)
        {
            return ReadDoubleWord(offset);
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

        private const long MasterControlRegisterOffset = 0x0;
        private const uint InitializationRequest = 1u << 0;
        private const uint SleepRequest = 1u << 1;
        private const int NumberOfReceiveFifos = 2;
    }
}
